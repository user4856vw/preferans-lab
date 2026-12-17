package org.preferanslab;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.SystemClock;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.uiautomator.By;
import androidx.test.uiautomator.BySelector;
import androidx.test.uiautomator.StaleObjectException;
import androidx.test.uiautomator.UiDevice;
import androidx.test.uiautomator.UiObject2;
import androidx.test.uiautomator.Until;

import java.io.IOException;
import java.io.InputStream;
import java.util.concurrent.Callable;
import java.util.concurrent.FutureTask;
import java.util.regex.Pattern;

import static org.junit.Assert.*;

/** Shared device interactions for the disposable, English-language DocumentsUI fixture. */
final class PortableSafDevice {
    final Instrumentation instrumentation = InstrumentationRegistry.getInstrumentation();
    final Context target = instrumentation.getTargetContext();
    final UiDevice device = UiDevice.getInstance(instrumentation);
    final PortableStorage storage = new PortableStorage(target);

    <T> T main(Callable<T> action) throws Exception {
        FutureTask<T> call = new FutureTask<>(action);
        instrumentation.runOnMainSync(call);
        return call.get();
    }

    byte[] completedTraining() throws Exception {
        TableActivity table = (TableActivity) open(new Intent(target, TableActivity.class)
                .putExtra("competitive", false).putExtra(TableActivity.OPEN_TRAINING, true));
        try {
            return main(() -> {
                assertFalse(table.competitive);
                table.startPracticeAuction(true);
                table.paused = true;
                for (int move = 0; move < 30; move++) table.append(table.read(2).getInt("recommendation"));
                assertTrue(table.done());
                assertEquals(30, table.path.size());
                return PortableDeal.completed(DealExport.fixture(table)).encode();
            });
        } finally { instrumentation.runOnMainSync(table::finish); }
    }

    private Activity open(Intent intent) {
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        return instrumentation.startActivitySync(intent);
    }

    void startExport(byte[] payload, String filename, boolean useRememberedDirectory) {
        if (!useRememberedDirectory) storage.forget(storage.remembered());
        open(new Intent(target, DealArchiveActivity.class).putExtra(DealArchiveActivity.EXPORT_PAYLOAD, payload)
                .putExtra(DealArchiveActivity.EXPORT_TITLE, filename));
        assertEquals(filename, object(By.res(target.getPackageName(), "portable_filename")).getText());
        clickFresh(By.res("android", "button1").pkg(target.getPackageName()));
    }

    UiObject2 object(BySelector selector) {
        UiObject2 item = device.wait(Until.findObject(selector), 15000);
        assertNotNull("Missing application or system picker control: " + selector, item);
        return item;
    }

    private static final Pattern DOCUMENTS_UI =
        Pattern.compile("(?:com\\.android|com\\.google\\.android)\\.documentsui");

    // A DocumentsUI transition can invalidate the accessibility node between
    // findObject() and click(). Reacquire only that node; never retry the test
    // or a publication, or turn a missing/disabled control into a success.
    void clickFresh(BySelector selector) {
        long deadline = SystemClock.elapsedRealtime() + 15000;
        int stale = 0;
        while (SystemClock.elapsedRealtime() < deadline) {
            UiObject2 item = device.wait(Until.findObject(selector),
                    Math.max(1, deadline - SystemClock.elapsedRealtime()));
            assertNotNull("Missing application or system picker control: " + selector, item);
            try {
                assertTrue("Disabled control: " + selector, item.isEnabled());
                item.click();
                return;
            } catch (StaleObjectException invalidated) {
                android.util.Log.i("PreferansLab", "Reacquiring stale accessibility node " + (++stale));
                SystemClock.sleep(100);
            }
        }
        fail("Control kept becoming stale: " + selector + " (" + stale + " invalidations)");
    }

    void clickPicker(BySelector selector) {
        clickFresh(selector.pkg(DOCUMENTS_UI));
    }

    void root(String title) {
        assertTrue("System DocumentsUI did not open", device.wait(Until.hasObject(By.pkg(DOCUMENTS_UI)), 15000));
        BySelector targetRoot = By.text(title).pkg(DOCUMENTS_UI);
        // A toolbar can show the same root title; open the navigation drawer
        // whenever its explicit open action is available before locating a row.
        BySelector drawer = By.desc(Pattern.compile("(?i)show roots|open navigation drawer")).pkg(DOCUMENTS_UI);
        if (device.wait(Until.hasObject(drawer), 5000)) clickFresh(drawer);
        device.waitForIdle(5000);
        clickFresh(targetRoot);
    }

    void confirmFolder() {
        clickPicker(By.text(Pattern.compile("(?i)use this folder")));
        // The confirmation may be a system dialog; retain the exact semantic label.
        clickFresh(By.text(Pattern.compile("(?i)allow")));
    }

    Uri awaitSaved() {
        object(By.text("Файл сохранён"));
        Uri remembered = storage.remembered();
        assertNotNull("Provider did not grant persistent read/write access", remembered);
        clickFresh(By.res("android", "button1").pkg(target.getPackageName()));
        return remembered;
    }

    Uri find(Uri tree, String name) throws IOException {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
        try (Cursor cursor = target.getContentResolver().query(children,
                new String[]{Document.COLUMN_DISPLAY_NAME, Document.COLUMN_DOCUMENT_ID}, null, null)) {
            if (cursor == null) throw new IOException("fixture directory query returned no cursor");
            Uri found = null;
            while (cursor.moveToNext()) {
                if (!name.equals(cursor.getString(0))) continue;
                assertNull("Duplicate document in the fixture tree", found);
                found = DocumentsContract.buildDocumentUriUsingTree(tree, cursor.getString(1));
            }
            return found;
        }
    }

    byte[] read(Uri document) throws IOException {
        assertNotNull("Missing fixture document", document);
        try (InputStream input = target.getContentResolver().openInputStream(document)) { return PortableDeal.read(input); }
    }

    String checkpoint() { return target.getSharedPreferences(TableActivity.SESSION, 0).getString("state", null); }

    void importFromPicker(String rootTitle, String subdirectory, String name) throws Exception {
        String pool = checkpoint();
        int entries = new DealArchive(target).list().size();
        Instrumentation.ActivityMonitor monitor = instrumentation.addMonitor(TableActivity.class.getName(), null, false);
        try {
            open(new Intent(target, DealArchiveActivity.class));
            clickFresh(By.text("Загрузить файл раздачи").pkg(target.getPackageName()));
            root(rootTitle);
            if (subdirectory != null) clickPicker(By.text(subdirectory));
            clickPicker(By.text(name));
            TableActivity replay = (TableActivity) instrumentation.waitForMonitorWithTimeout(monitor, 15000);
            assertNotNull("Imported deal did not open training", replay);
            assertTrue(main(() -> !replay.competitive && replay.openTraining() && replay.model != null && replay.path.isEmpty()));
            object(By.text("Тренировка · открытые карты"));
            clickFresh(By.text("Вперёд на ход").pkg(target.getPackageName()));
            assertEquals(1, main(() -> replay.path.size()).intValue());
            assertEquals(entries + 1, new DealArchive(target).list().size());
            assertEquals(pool, checkpoint());
        } finally { instrumentation.removeMonitor(monitor); }
    }

    boolean hasPersistentPermission(Uri tree) {
        return target.getContentResolver().getPersistedUriPermissions().stream().anyMatch(grant ->
                grant.getUri().equals(tree) && grant.isReadPermission() && grant.isWritePermission());
    }

    void release(Uri tree) {
        if (hasPersistentPermission(tree)) {
            ContentResolver resolver = target.getContentResolver();
            resolver.releasePersistableUriPermission(tree, Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        }
        storage.forget(tree);
    }
}
