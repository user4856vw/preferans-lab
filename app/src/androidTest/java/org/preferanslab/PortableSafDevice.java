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
    private String diagnosticRoot;
    private boolean archivePrepared;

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
        } catch (Exception | AssertionError failure) {
            instrumentation.runOnMainSync(table::finish);
            throw failure;
        }
        // On success the next explicit launch clears this task atomically.
        // Finishing its sole activity first causes an unnecessary launcher
        // foreground transition and can leave the subsequent Home unfocused.
    }

    private Activity open(Intent intent) {
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        return instrumentation.startActivitySync(intent);
    }

    // Replace the still-running training fixture with the focused Home window.
    // The archive launch then starts from an app-owned task, not the launcher.
    private void prepareArchive() throws Exception {
        if (archivePrepared) return;
        new MigrationSessionTest().home();
        DeviceChecks.reveal("Игровой стол", () -> DeviceChecks.homeButton("Игровой стол"));
        DiagnosticProbe.note("saf-home focused and game action fully visible");
        archivePrepared = true;
    }

    void preparePortraitArchive() throws Exception {
        new TableSmokeTest().launchPortraitHome();
        archivePrepared = true;
    }

    private UiObject2 awaitExportDialog(String filename) {
        String pkg = target.getPackageName();
        BySelector field = By.res(pkg, "portable_filename");
        BySelector positive = By.res("android", "button1").pkg(pkg);
        UiObject2[] ready = new UiObject2[1];
        DeviceChecks.await("Export filename and confirmation did not become ready", () -> {
            if (!pkg.equals(device.getCurrentPackageName())) return false;
            UiObject2 name = device.findObject(field);
            if (!DeviceChecks.visible(name) || !name.isEnabled()) return false;
            if (!filename.equals(name.getText())) return false;
            UiObject2 button = device.findObject(positive);
            if (!DeviceChecks.visible(button) || !button.isEnabled() || !button.isClickable()) return false;
            ready[0] = button;
            return true;
        });
        return ready[0];
    }

    private android.view.View focusedExportConfirm(String filename) {
        for (android.view.View root : android.view.inspector.WindowInspector.getGlobalWindowViews()) {
            if (!DeviceChecks.readyWindow(root)) continue;
            android.view.View field = root.findViewById(R.id.portable_filename);
            android.view.View positive = root.findViewById(android.R.id.button1);
            if (field instanceof android.widget.EditText && field.isShown() && field.isEnabled()
                    && filename.contentEquals(((android.widget.EditText)field).getText())
                    && positive instanceof android.widget.Button) return positive;
        }
        return null;
    }

    void startExport(byte[] payload, String filename, boolean useRememberedDirectory) throws Exception {
        Activity archive = null;
        String phase = "prepare";
        try {
            DiagnosticProbe.note("saf-export begin foreground=" + device.getCurrentPackageName()
                    + " prepared=" + archivePrepared + " remembered=" + useRememberedDirectory);
            assertNotNull("Missing export fixture", payload);
            assertTrue("Invalid export size", payload.length > 0 && payload.length <= PortableDeal.MAX_BYTES);
            prepareArchive();
            if (!useRememberedDirectory) storage.forget(storage.remembered());
            phase = "launch";
            DiagnosticProbe.note("saf-export launch foreground=" + device.getCurrentPackageName());
            archive = open(new Intent(target, DealArchiveActivity.class).putExtra(DealArchiveActivity.EXPORT_PAYLOAD, payload)
                    .putExtra(DealArchiveActivity.EXPORT_TITLE, filename));
            assertTrue("Unexpected export activity", archive instanceof DealArchiveActivity);
            phase = "dialog";
            awaitExportDialog(filename);
            phase = "confirm";
            DiagnosticProbe.note("saf-export verified filename and positive action");
            DeviceChecks.tapFocused(device, "portable export confirmation", () -> focusedExportConfirm(filename));
        } catch (AssertionError | Exception failure) {
            diagnoseExport(phase, archive, filename);
            throw failure;
        }
    }

    // Report only state flags. Do not copy document names, clipboard data or game contents into logs.
    private void diagnoseExport(String phase, Activity archive, String filename) {
        DiagnosticProbe.note("saf-export failed phase=" + phase);
        DiagnosticProbe.activities("saf-export");
        try {
            DiagnosticProbe.note("saf-export foreground=" + device.getCurrentPackageName()
                    + " awake=" + device.isScreenOn() + " rotation=" + device.getDisplayRotation()
                    + " launcherANR=" + device.hasObject(By.pkg("android").text("Pixel Launcher isn't responding"))
                    + " accessibleField=" + device.hasObject(By.res(target.getPackageName(), "portable_filename"))
                    + " accessiblePositive=" + device.hasObject(By.res("android", "button1").pkg(target.getPackageName())));
            main(() -> {
                if (archive != null) DiagnosticProbe.note("saf-export original destroyed=" + archive.isDestroyed()
                        + " finishing=" + archive.isFinishing() + " intentPayload="
                        + archive.getIntent().hasExtra(DealArchiveActivity.EXPORT_PAYLOAD));
                if (android.os.Build.VERSION.SDK_INT >= 29) {
                    java.util.List<android.view.View> roots = android.view.inspector.WindowInspector.getGlobalWindowViews();
                    DiagnosticProbe.note("saf-export windowCount=" + roots.size());
                    for (android.view.View root : roots) {
                        android.view.View field = root.findViewById(R.id.portable_filename);
                        DiagnosticProbe.note("saf-export window focus=" + root.hasWindowFocus()
                                + " attached=" + root.isAttachedToWindow() + " layout=" + root.isLayoutRequested()
                                + " field=" + (field != null) + " shown=" + (field != null && field.isShown())
                                + " visible=" + (field != null && field.getGlobalVisibleRect(new android.graphics.Rect()))
                                + " nameMatches=" + (field instanceof android.widget.EditText
                                    && filename.contentEquals(((android.widget.EditText) field).getText()))
                                + " positive=" + (root.findViewById(android.R.id.button1) != null));
                    }
                }
                return null;
            });
        } catch (Exception | AssertionError unavailable) {
            DiagnosticProbe.note("saf-export diagnostic unavailable=" + unavailable.getClass().getSimpleName());
        }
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
        boolean diagnosed = false;
        while (SystemClock.elapsedRealtime() < deadline) {
            UiObject2 item;
            try {
                item = device.findObject(selector);
                if (!DeviceChecks.visible(item)) {
                    SystemClock.sleep(75);
                    continue;
                }
                boolean enabled = item.isEnabled();
                if (!enabled && !diagnosed) {
                    diagnosed = true;
                    DiagnosticProbe.note("saf-disabled selector=" + selector + " package=" + device.getCurrentPackageName());
                    DiagnosticProbe.snapshot(device, "saf-disabled-immediate");
                    if (PortableSafFixtureProvider.TITLE.equals(diagnosticRoot)) {
                        try {
                            Uri tree = DocumentsContract.buildTreeDocumentUri(PortableSafFixtureProvider.AUTHORITY,
                                    PortableSafFixtureProvider.ROOT_ID);
                            android.os.Bundle state = target.getContentResolver().call(tree,
                                    PortableSafFixtureProvider.CONTROL, "state", null);
                            DiagnosticProbe.note("saf-provider state=" + (state == null ? "missing" :
                                    " mode=" + state.getString("mode") + " creates=" + state.getInt("creates")
                                    + " writes=" + state.getInt("writes") + " renames=" + state.getInt("renames")
                                    + " reads=" + state.getInt("reads")));
                        } catch (RuntimeException e) {
                            DiagnosticProbe.note("saf-provider observation unavailable: " + e.getClass().getSimpleName());
                        }
                    }
                    SystemClock.sleep(2000);
                    try {
                        UiObject2 later = device.findObject(selector);
                        DiagnosticProbe.note("saf-disabled-2s present=" + (later != null)
                                + (later == null ? "" : " enabled=" + later.isEnabled()));
                    } catch (RuntimeException e) {
                        DiagnosticProbe.note("saf-disabled-2s observation unavailable: " + e.getClass().getSimpleName());
                    }
                    DiagnosticProbe.snapshot(device, "saf-disabled-2s");
                }
                if (!enabled) {
                    SystemClock.sleep(75);
                    continue;
                }
            } catch (StaleObjectException invalidated) {
                SystemClock.sleep(75);
                continue;
            }
            // Never handle a stale exception after a tap as permission to repeat it.
            item.click();
            return;
        }
        fail("No visible enabled picker control before deadline: " + selector);
    }

    void clickPicker(BySelector selector) {
        clickFresh(selector.pkg(DOCUMENTS_UI));
    }

    private static BySelector pickerResource(String id) {
        return By.res(Pattern.compile(DOCUMENTS_UI.pattern() + ":id/" + id));
    }

    void awaitFolder(String directory, boolean portrait) {
        int wanted = portrait ? android.view.Surface.ROTATION_0 : android.view.Surface.ROTATION_90;
        BySelector crumb = pickerResource("breadcrumb_text").text(directory);
        DeviceChecks.await("Picker did not show the selected folder at rotation " + wanted, () -> {
            int w = device.getDisplayWidth(), h = device.getDisplayHeight();
            return device.getDisplayRotation() == wanted && w > 0 && h > 0 && (portrait ? h > w : w > h)
                    && DeviceChecks.visible(device.findObject(crumb));
        });
    }

    private void showRoots(BySelector roots, BySelector drawer) {
        UiObject2[] open = new UiObject2[1];
        DeviceChecks.await("Neither the roots list nor its open control became ready", () -> {
            if (DeviceChecks.visible(device.findObject(roots))) return true;
            UiObject2 button = device.findObject(drawer);
            if (!DeviceChecks.visible(button) || !button.isEnabled() || !button.isClickable()) return false;
            // The list can finish binding while the toolbar is being queried.
            if (DeviceChecks.visible(device.findObject(roots))) return true;
            open[0] = button;
            return true;
        });
        if (open[0] != null) open[0].click();
    }

    void root(String title) {
        diagnosticRoot = null;
        try {
            assertTrue("System DocumentsUI did not open", device.wait(Until.hasObject(By.pkg(DOCUMENTS_UI)), 15000));
            // Run 100: the unscoped title click did not establish the requested
            // destination; the picker was at the blocked primary storage root. Select only a row
            // of the DocumentsUI roots list, never a toolbar or breadcrumb.
            BySelector roots = pickerResource("roots_list");
            BySelector drawer = By.desc(Pattern.compile("(?i)show roots|open navigation drawer")).pkg(DOCUMENTS_UI);
            BySelector rowTitle = By.res("android", "title").pkg(DOCUMENTS_UI).text(title);
            showRoots(roots, drawer);
            UiObject2[] selected = new UiObject2[1];
            DeviceChecks.await("Requested root row missing or disabled: " + title, () -> {
                UiObject2 list = device.findObject(roots);
                if (!DeviceChecks.visible(list)) return false;
                java.util.List<UiObject2> rows = list.findObjects(rowTitle);
                assertTrue("Ambiguous root rows: " + title, rows.size() <= 1);
                if (rows.isEmpty()) return false;
                UiObject2 row = rows.get(0);
                if (!DeviceChecks.visible(row) || !row.isEnabled()) return false;
                DiagnosticProbe.note("saf-select-root title=" + title + " row=" + row.getResourceName()
                        + " bounds=" + row.getVisibleBounds());
                selected[0] = row;
                return true;
            });
            selected[0].click();
            // Confirm the actual destination through the independent breadcrumb.
            // A successful tap on a matching title is not evidence of navigation.
            device.waitForIdle(5000);
            BySelector crumb = pickerResource("breadcrumb_text").text(title);
            assertTrue("Picker did not navigate to root: " + title, device.wait(Until.hasObject(crumb), 15000));
            SystemClock.sleep(400);
            assertTrue("Picker root did not remain selected: " + title, device.hasObject(crumb));
            diagnosticRoot = title;
            DiagnosticProbe.note("saf-root-selected actual-breadcrumb=" + title);
        } catch (AssertionError | RuntimeException failure) {
            DiagnosticProbe.snapshot(device, "saf-root-navigation-failed");
            throw failure;
        }
    }

    private void enterDirectory(String name) {
        BySelector title = By.res("android", "title").pkg(DOCUMENTS_UI).text(name);
        UiObject2[] selected = new UiObject2[1];
        DeviceChecks.await("Missing unique folder in the DocumentsUI file list", () -> {
            UiObject2 list = device.findObject(pickerResource("dir_list"));
            if (!DeviceChecks.visible(list)) return false;
            java.util.List<UiObject2> entries = list.findObjects(title);
            assertTrue("Ambiguous directory in the picker", entries.size() <= 1);
            if (entries.isEmpty() || !DeviceChecks.visible(entries.get(0)) || !entries.get(0).isEnabled()) return false;
            selected[0] = entries.get(0);
            return true;
        });
        selected[0].click();
        awaitFolder(name, true);
    }

    void downloadChild(String directory) {
        // The Downloads shortcut may be excluded from a tree picker. Traverse the
        // physical primary volume and verify each breadcrumb before going further.
        try {
            root(android.os.Build.MODEL);
            enterDirectory("Download");
            enterDirectory(directory);
            DiagnosticProbe.note("saf-download confirmed primary volume, Download and unique child");
        } catch (AssertionError | RuntimeException failure) {
            DiagnosticProbe.snapshot(device, "saf-root-navigation-failed");
            throw failure;
        }
    }

    void confirmFolder() {
        DiagnosticProbe.note("saf-confirm-folder package=" + device.getCurrentPackageName()
                + " persistedGrants=" + target.getContentResolver().getPersistedUriPermissions().size());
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
            if (subdirectory == null) root(rootTitle);
            else {
                assertEquals("Downloads", rootTitle);
                downloadChild(subdirectory);
            }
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

// Diagnostic-only helper. Cache files are not part of retained user data;
// the host retrieves only these named observations on the disposable emulator.
final class DiagnosticProbe {
    static void note(String message) {
        android.util.Log.i("PreferansDiag", message.replace('\n', ' ').replace('\r', ' '));
    }

    static void activities(String label) {
        try {
            InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> {
                StringBuilder names = new StringBuilder();
                for (android.app.Activity a : androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry
                        .getInstance().getActivitiesInStage(androidx.test.runner.lifecycle.Stage.RESUMED)) {
                    names.append(a.getClass().getSimpleName()).append(" finishing=").append(a.isFinishing()).append(';');
                }
                note(label + " resumed=" + names);
            });
        } catch (RuntimeException e) {
            note(label + " activity observation unavailable: " + e.getClass().getSimpleName());
        }
    }

    static void snapshot(UiDevice device, String label) {
        java.io.File dir;
        try {
            dir = new java.io.File(InstrumentationRegistry.getInstrumentation()
                    .getTargetContext().getCacheDir(), "wp11-diagnostics");
            if (!dir.isDirectory() && !dir.mkdirs()) throw new IOException("diagnostic directory unavailable");
        } catch (Exception e) {
            note(label + " snapshot unavailable: " + e.getClass().getSimpleName());
            return;
        }
        // Independent failure channels: a screenshot failure must not
        // suppress the window hierarchy, or vice versa.
        try {
            note(label + " package=" + device.getCurrentPackageName());
        } catch (Exception e) {
            note(label + " package unavailable: " + e.getClass().getSimpleName());
        }
        try {
            note(label + " screenshot=" + device.takeScreenshot(new java.io.File(dir, label + ".png")));
        } catch (Exception e) {
            note(label + " screenshot unavailable: " + e.getClass().getSimpleName());
        }
        try {
            device.dumpWindowHierarchy(new java.io.File(dir, label + ".xml"));
            note(label + " hierarchy captured");
        } catch (Exception e) {
            note(label + " hierarchy unavailable: " + e.getClass().getSimpleName());
        }
    }
}
