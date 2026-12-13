package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.ProviderInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.widget.EditText;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowAlertDialog;
import org.robolectric.shadows.ShadowContentResolver;

import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.TimeUnit;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class StageOnePortableStorageVerification {
    private static final String PENDING = "pending:test";
    private static final String TEMPORARY = "PreferansLab-export-59968849-1858-4387-86f5-60b11074b1d0.pending.json";
    private static final byte[] EXPORT = {2, 1, 4};
    private static final byte[] FOREIGN = {9, 8, 7};

    private static Context context() { return RuntimeEnvironment.getApplication(); }
    private static SharedPreferences journal() { return context().getSharedPreferences("portable-test", 0); }

    @Test public void filenameLimitIncludesTheSuffixAndNormalizationIsIdempotent() throws Exception {
        String base = "x".repeat(79);
        assertEquals(84, PortableStorage.filename(base).length());
        assertEquals(base + ".json", PortableStorage.filename(PortableStorage.filename(base)));
        for (int length = 79; length <= 84; length++) {
            final int size = length;
            if (size > 79) assertThrows(IOException.class, () -> PortableStorage.filename("x".repeat(size)));
            String complete = "x".repeat(size - 5) + ".json";
            assertEquals(complete, PortableStorage.filename(complete));
        }
        assertThrows(IOException.class, () -> PortableStorage.filename("x".repeat(80) + ".json"));
        assertEquals(base + ".JSON", PortableStorage.filename("  " + base + ".JSON   "));
    }

    @Test public void unicodeRoundTripsWhileUnsafeNamesAreRejected() throws Exception {
        String unicode = "Раздача-ё-e\u0301-🂡";
        assertEquals(unicode + ".json", PortableStorage.filename(unicode));
        assertEquals(PortableStorage.filename(unicode), PortableStorage.filename(PortableStorage.filename(unicode)));
        String boundary = "🂡".repeat(39) + "я";
        assertEquals(84, PortableStorage.filename(boundary).length());
        assertThrows(IOException.class, () -> PortableStorage.filename(boundary + "я"));
        for (String invalid : new String[]{null, " ", ".json", "../outside", "a/b", "a\\b", "a\n", "a\u0000b", "a\uD800",
                "PreferansLab-export-test", "preferanslab-export-test"})
            assertThrows(IOException.class, () -> PortableStorage.filename(invalid));
    }

    @Test public void dialogRejectsLongNamesBeforePickerAndPublishesTheCorrectedName() throws Exception {
        Context context = context();
        PortableSafFixtureProvider provider = new PortableSafFixtureProvider();
        ProviderInfo info = new ProviderInfo();
        info.authority = PortableSafFixtureProvider.AUTHORITY;
        info.exported = true;
        info.grantUriPermissions = true;
        info.readPermission = info.writePermission = "android.permission.MANAGE_DOCUMENTS";
        provider.attachInfo(context, info);
        ShadowContentResolver.registerProviderInternal(info.authority, provider);
        Uri selected = DocumentsContract.buildTreeDocumentUri(info.authority, PortableSafFixtureProvider.ROOT_ID);
        Intent launch = new Intent(context, DealArchiveActivity.class).putExtra(DealArchiveActivity.EXPORT_PAYLOAD, EXPORT);
        try (ActivityController<DealArchiveActivity> controller = Robolectric.buildActivity(DealArchiveActivity.class, launch).setup()) {
            DealArchiveActivity activity = controller.get();
            ShadowActivity shadow = Shadows.shadowOf(activity);
            AlertDialog dialog = ShadowAlertDialog.getLatestAlertDialog();
            EditText field = dialog.findViewById(R.id.portable_filename);
            assertNotNull(field);
            for (int length = 80; length <= 85; length++) {
                String raw = "x".repeat(length);
                field.setText(raw);
                assertEquals(raw, field.getText().toString());
                assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
                assertTrue(dialog.isShowing());
                assertTrue(String.valueOf(field.getError()).contains("84"));
                assertNull(shadow.getNextStartedActivityForResult());
            }
            field.setText("unsafe/name");
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
            assertNotNull(field.getError());
            assertNull(shadow.getNextStartedActivityForResult());
            String raw = "я".repeat(79);
            field.setText(raw);
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
            ShadowActivity.IntentForResult picker = shadow.getNextStartedActivityForResult();
            assertNotNull(picker);
            assertEquals(Intent.ACTION_OPEN_DOCUMENT_TREE, picker.intent.getAction());
            activity.onActivityResult(picker.requestCode, Activity.RESULT_OK, new Intent().setData(selected));
            long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);
            AlertDialog result;
            do {
                Shadows.shadowOf(Looper.getMainLooper()).idle();
                result = ShadowAlertDialog.getLatestAlertDialog();
                if (result != dialog && result.isShowing()) break;
                Thread.sleep(25);
            } while (System.nanoTime() < deadline);
            assertNotSame("The app must confirm the corrected export", dialog, result);
            assertEquals("Файл сохранён", Shadows.shadowOf(result).getTitle());
            Uri published = onlyDocument(context.getContentResolver(), selected, raw + ".json");
            try (InputStream input = context.getContentResolver().openInputStream(published)) {
                assertArrayEquals(EXPORT, PortableDeal.read(input));
            }
        }
    }

    private static Uri onlyDocument(ContentResolver resolver, Uri tree, String filename) {
        Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
        try (Cursor cursor = resolver.query(children,
                new String[]{Document.COLUMN_DISPLAY_NAME, Document.COLUMN_DOCUMENT_ID}, null, null)) {
            assertNotNull(cursor);
            assertEquals("Only the requested complete file should exist", 1, cursor.getCount());
            assertTrue(cursor.moveToFirst());
            assertEquals(filename, cursor.getString(0));
            return DocumentsContract.buildDocumentUriUsingTree(tree, cursor.getString(1));
        }
    }

    @Test public void lateCollisionNeverDeletesDestinationAndAllowsRetry() throws Exception {
        FaultTree tree = new FaultTree();
        tree.renameFault = RenameFault.RACE;
        assertThrows(IOException.class, () -> PortableStorage.publish(tree, journal(), PENDING, "collision", EXPORT));
        assertNotNull("Provider race was never executed", tree.foreign);
        assertArrayEquals(FOREIGN, tree.read(tree.foreign));
        assertEquals(tree.foreign, tree.find("collision.json"));
        assertFalse(tree.deleted.contains(tree.foreign));
        assertEquals(1, tree.deleted.size());
        tree.renameFault = RenameFault.NONE;
        Uri retry = PortableStorage.publish(tree, journal(), PENDING, "retry", EXPORT);
        assertArrayEquals(EXPORT, tree.read(retry));
        assertArrayEquals(FOREIGN, tree.read(tree.foreign));
        assertTrue(journal().getAll().isEmpty());
    }

    @Test public void ambiguousCompletedRenamePreservesBothTargetAndUnrelatedFile() throws Exception {
        FaultTree tree = new FaultTree();
        Uri retained = tree.add("unrelated.json", FOREIGN);
        tree.foreign = retained;
        tree.renameFault = RenameFault.WRONG_URI;
        assertThrows(IOException.class, () -> PortableStorage.publish(tree, journal(), PENDING, "new", EXPORT));
        assertArrayEquals(EXPORT, tree.read(tree.find("new.json")));
        assertArrayEquals(FOREIGN, tree.read(retained));
        assertTrue(tree.deleted.isEmpty());
    }

    @Test public void unverifiedCreateResponseCannotWriteOrDeleteAnExistingDocument() {
        FaultTree tree = new FaultTree();
        Uri retained = tree.add("keep.json", FOREIGN);
        tree.createAlias = retained;
        assertThrows(IOException.class, () -> PortableStorage.publish(tree, journal(), PENDING, "new", EXPORT));
        assertArrayEquals(FOREIGN, tree.read(retained));
        assertEquals(0, tree.writes);
        assertTrue(tree.deleted.isEmpty());
    }

    @Test public void recoveryPreservesIdentityMismatchesAndNameOnlyReservations() throws Exception {
        FaultTree tree = new FaultTree();
        Uri replacement = tree.add(TEMPORARY, FOREIGN);
        journal().edit().putString(PENDING, TEMPORARY).putString(PENDING + ":document", "content://fixture/replaced").commit();
        PortableStorage.publish(tree, journal(), PENDING, "with-identity", EXPORT);
        assertArrayEquals(FOREIGN, tree.read(replacement));
        journal().edit().putString(PENDING, TEMPORARY).commit();
        PortableStorage.publish(tree, journal(), PENDING, "old-reservation", EXPORT);
        assertArrayEquals(FOREIGN, tree.read(replacement));
        assertTrue(tree.deleted.isEmpty());
        assertTrue(journal().getAll().isEmpty());
    }

    private enum RenameFault { NONE, RACE, WRONG_URI }

    private static final class FaultTree implements PortableStorage.DocumentTree {
        final Map<Uri, String> names = new LinkedHashMap<>();
        final Map<Uri, byte[]> files = new LinkedHashMap<>();
        final List<Uri> deleted = new ArrayList<>();
        Uri foreign, createAlias;
        int serial, writes;
        RenameFault renameFault = RenameFault.NONE;

        Uri add(String name, byte[] payload) {
            Uri document = Uri.parse("content://fixture/" + ++serial);
            names.put(document, name);
            files.put(document, payload);
            return document;
        }

        @Override public Uri find(String name) {
            for (Map.Entry<Uri, String> entry : names.entrySet())
                if (name.equalsIgnoreCase(entry.getValue())) return entry.getKey();
            return null;
        }

        @Override public Uri create(String name) { return createAlias == null ? add(name, new byte[0]) : createAlias; }
        @Override public String name(Uri file) { return names.get(file); }
        @Override public void write(Uri file, byte[] payload) { files.put(file, payload); writes++; }
        @Override public byte[] read(Uri file) { return files.get(file); }
        @Override public Uri rename(Uri file, String name) {
            if (renameFault == RenameFault.RACE) {
                foreign = add(name, FOREIGN);
                return foreign;
            }
            names.put(file, name);
            return renameFault == RenameFault.WRONG_URI ? foreign : file;
        }
        @Override public void delete(Uri file) { deleted.add(file); names.remove(file); files.remove(file); }
    }
}
