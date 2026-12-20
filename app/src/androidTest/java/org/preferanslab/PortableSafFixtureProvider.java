package org.preferanslab;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.os.Binder;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.provider.DocumentsContract.Root;
import android.provider.DocumentsProvider;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.Map;
import java.util.UUID;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/** Test APK only. The system picker grants this tree through the normal SAF. */
public final class PortableSafFixtureProvider extends DocumentsProvider {
    static final String AUTHORITY = "org.preferanslab.test.stageone.documents";
    static final String TITLE = "Preferans Lab SAF fixture";
    static final String ROOT_ID = "fixture";
    static final String TARGET_PACKAGE = "org.preferanslab";
    static final String RETAINED = "retained.json";
    static final byte[] FOREIGN = {41, 12, 4};
    static final String CONTROL = "wp1_saf_control";
    static final String NORMAL = "normal", NO_RENAME = "no_rename", PIPE = "pipe";
    static final String ALIAS_CREATE = "alias_create", RACE = "race", AMBIGUOUS = "ambiguous", HOLD = "hold";
    private static final String DOC = "doc:";
    private static final String DIR_MIME = Document.MIME_TYPE_DIR;
    private static final String[] ROOT_COLUMNS = {Root.COLUMN_ROOT_ID, Root.COLUMN_DOCUMENT_ID, Root.COLUMN_TITLE,
            Root.COLUMN_FLAGS, Root.COLUMN_MIME_TYPES, Root.COLUMN_AVAILABLE_BYTES};
    private static final String[] DOCUMENT_COLUMNS = {Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE, Document.COLUMN_FLAGS, Document.COLUMN_SIZE, Document.COLUMN_LAST_MODIFIED};

    private SharedPreferences records;
    private File directory;
    private boolean renameHeld;
    private CountDownLatch releaseHold = new CountDownLatch(1);

    @Override public boolean onCreate() {
        Context context = getContext();
        directory = new File(context.getFilesDir(), "wp1-saf-fixture");
        if (!directory.isDirectory() && !directory.mkdirs()) return false;
        records = context.getSharedPreferences("wp1-saf-fixture", Context.MODE_PRIVATE);
        return true;
    }

    @Override public Cursor queryRoots(String[] projection) {
        MatrixCursor cursor = new MatrixCursor(projection == null ? ROOT_COLUMNS : projection);
        MatrixCursor.RowBuilder row = cursor.newRow();
        row.add(Root.COLUMN_ROOT_ID, ROOT_ID).add(Root.COLUMN_DOCUMENT_ID, ROOT_ID).add(Root.COLUMN_TITLE, TITLE)
                .add(Root.COLUMN_FLAGS, Root.FLAG_LOCAL_ONLY | Root.FLAG_SUPPORTS_CREATE | Root.FLAG_SUPPORTS_IS_CHILD)
                .add(Root.COLUMN_MIME_TYPES, "*/*").add(Root.COLUMN_AVAILABLE_BYTES, directory.getUsableSpace());
        return cursor;
    }

    @Override public synchronized Cursor queryDocument(String id, String[] projection) throws FileNotFoundException {
        MatrixCursor cursor = new MatrixCursor(projection == null ? DOCUMENT_COLUMNS : projection);
        addDocument(cursor, id);
        return cursor;
    }

    @Override public synchronized Cursor queryChildDocuments(String parent, String[] projection, String sortOrder)
            throws FileNotFoundException {
        requireRoot(parent);
        MatrixCursor cursor = new MatrixCursor(projection == null ? DOCUMENT_COLUMNS : projection);
        for (String id : records.getAll().keySet()) if (id.startsWith(DOC)) addDocument(cursor, id.substring(DOC.length()));
        return cursor;
    }

    private void addDocument(MatrixCursor cursor, String id) throws FileNotFoundException {
        MatrixCursor.RowBuilder row = cursor.newRow();
        row.add(Document.COLUMN_DOCUMENT_ID, id);
        if (ROOT_ID.equals(id)) {
            row.add(Document.COLUMN_DISPLAY_NAME, TITLE).add(Document.COLUMN_MIME_TYPE, DIR_MIME)
                    .add(Document.COLUMN_FLAGS, Document.FLAG_DIR_SUPPORTS_CREATE);
        } else {
            File file = file(id);
            int flags = Document.FLAG_SUPPORTS_WRITE | Document.FLAG_SUPPORTS_DELETE;
            if (!NO_RENAME.equals(mode())) flags |= Document.FLAG_SUPPORTS_RENAME;
            row.add(Document.COLUMN_DISPLAY_NAME, records.getString(DOC + id, null))
                    .add(Document.COLUMN_MIME_TYPE, "application/json").add(Document.COLUMN_FLAGS, flags)
                    .add(Document.COLUMN_SIZE, file.length()).add(Document.COLUMN_LAST_MODIFIED, file.lastModified());
        }
    }

    @Override public synchronized boolean isChildDocument(String parent, String child) {
        return ROOT_ID.equals(parent) && records.contains(DOC + child);
    }

    @Override public synchronized String createDocument(String parent, String mime, String name) throws FileNotFoundException {
        requireRoot(parent);
        increment("creates");
        if (ALIAS_CREATE.equals(mode())) return requireName(RETAINED);
        return create(name, new byte[0]);
    }

    @Override public String renameDocument(String id, String name) throws FileNotFoundException {
        CountDownLatch hold;
        synchronized (this) {
            file(id);
            increment("renames");
            if (find(name) != null) throw new FileNotFoundException("fixture name collision");
            switch (mode()) {
                case RACE:
                    // A concurrent writer won after the app's final directory check.
                    String other = create(name, FOREIGN);
                    records.edit().putString("raceId", other).commit();
                    return other;
                case HOLD:
                    records.edit().putString("heldId", id).putString("heldTarget", name)
                            .putInt("heldCallerPid", Binder.getCallingPid()).commit();
                    hold = releaseHold;
                    renameHeld = true;
                    break;
                default:
                    if (!records.edit().putString(DOC + id, name).commit()) throw new FileNotFoundException("fixture rename failed");
                    return AMBIGUOUS.equals(mode()) ? requireName(RETAINED) : id;
            }
        }
        // Hold only the calling Binder thread. The observer can still read fixture state.
        try {
            if (Thread.holdsLock(this)) throw new IllegalStateException("rename blocked its own observer");
            hold.await(45, TimeUnit.SECONDS);
        }
        catch (InterruptedException stopped) { Thread.currentThread().interrupt(); }
        finally { synchronized (this) { renameHeld = false; } }
        throw new FileNotFoundException("fixture stopped before publishing");
    }

    @Override public synchronized void deleteDocument(String id) throws FileNotFoundException {
        if (!file(id).delete() || !records.edit().remove(DOC + id).putString("lastDeleted", id).commit())
            throw new FileNotFoundException("fixture delete failed");
        increment("deletes");
    }

    @Override public synchronized ParcelFileDescriptor openDocument(String id, String mode, CancellationSignal cancellation)
            throws FileNotFoundException {
        File file = file(id);
        if (mode.contains("w")) {
            increment("writes");
            if (PIPE.equals(mode())) return nonSyncableWriter();
        } else increment("reads");
        return ParcelFileDescriptor.open(file, ParcelFileDescriptor.parseMode(mode));
    }

    private ParcelFileDescriptor nonSyncableWriter() throws FileNotFoundException {
        try {
            ParcelFileDescriptor[] ends = ParcelFileDescriptor.createPipe();
            increment("pipes");
            new Thread(() -> {
                try (ParcelFileDescriptor.AutoCloseInputStream input = new ParcelFileDescriptor.AutoCloseInputStream(ends[0])) {
                    byte[] buffer = new byte[4096];
                    while (input.read(buffer) != -1) { /* Consume the write; fsync on the pipe must fail. */ }
                } catch (IOException stopped) { /* Test closes the pipe when the app rejects it. */ }
            }, "wp1-saf-fixture-pipe").start();
            return ends[1];
        } catch (IOException error) { throw notFound(error); }
    }

    @Override public Bundle call(String method, String argument, Bundle extras) {
        // DocumentsProvider dispatches renameDocument synchronously. An outer lock
        // here would keep state(), query and read blocked for the entire hold.
        if (!CONTROL.equals(method)) return super.call(method, argument, extras);
        return control(argument, extras);
    }

    private synchronized Bundle control(String argument, Bundle extras) {
        // No configuration endpoints are present in the application's APK.
        try {
            if (Binder.getCallingUid() != getContext().getPackageManager().getPackageUid(TARGET_PACKAGE, 0))
                throw new SecurityException("fixture controls require the application under instrumentation");
            switch (argument) {
                case "reset":
                    for (String key : records.getAll().keySet())
                        if (key.startsWith(DOC) && !file(key.substring(DOC.length())).delete())
                            throw new IOException("cannot reset the fixture");
                    if (!records.edit().clear().commit()) throw new IOException("cannot clear fixture bookkeeping");
                    create(RETAINED, FOREIGN);
                    break;
                case "mode":
                    releaseHold.countDown();
                    releaseHold = new CountDownLatch(1);
                    if (!records.edit().putString("mode", extras.getString("mode")).commit())
                        throw new IOException("cannot save fixture mode");
                    break;
                case "revoke":
                    long caller = Binder.clearCallingIdentity();
                    try {
                        // The picker grants access by activity result. The package-specific
                        // overload only revokes direct grants. Limit revocation to our test tree.
                        getContext().revokeUriPermission(DocumentsContract.buildTreeDocumentUri(AUTHORITY, ROOT_ID),
                                Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
                    } finally { Binder.restoreCallingIdentity(caller); }
                    break;
                case "state": break;
                default: throw new IllegalArgumentException("unknown fixture operator command");
            }
            Bundle state = new Bundle();
            // The persisted heldId alone also survives an expired hold.
            state.putBoolean("renameHeld", renameHeld);
            for (Map.Entry<String, ?> entry : records.getAll().entrySet()) {
                if (entry.getValue() instanceof String) state.putString(entry.getKey(), (String) entry.getValue());
                else if (entry.getValue() instanceof Integer) state.putInt(entry.getKey(), (Integer) entry.getValue());
            }
            return state;
        } catch (PackageManager.NameNotFoundException | IOException error) {
            throw new IllegalStateException("fixture control failed", error);
        }
    }

    private String mode() { return records.getString("mode", NORMAL); }

    private void increment(String key) { records.edit().putInt(key, records.getInt(key, 0) + 1).apply(); }

    private String create(String name, byte[] bytes) throws FileNotFoundException {
        if (find(name) != null) throw new FileNotFoundException("fixture name collision");
        String id = UUID.randomUUID().toString();
        File file = new File(directory, id);
        try (FileOutputStream stream = new FileOutputStream(file)) {
            stream.write(bytes);
            stream.getFD().sync();
        } catch (IOException error) { throw notFound(error); }
        if (!records.edit().putString(DOC + id, name).commit()) throw new FileNotFoundException("cannot remember fixture file");
        return id;
    }

    private File file(String id) throws FileNotFoundException {
        if (!records.contains(DOC + id)) throw new FileNotFoundException("unknown fixture file");
        return new File(directory, id);
    }

    private String find(String name) {
        for (Map.Entry<String, ?> entry : records.getAll().entrySet())
            if (entry.getKey().startsWith(DOC) && name.equalsIgnoreCase((String) entry.getValue()))
                return entry.getKey().substring(DOC.length());
        return null;
    }

    private String requireName(String name) throws FileNotFoundException {
        String id = find(name);
        if (id == null) throw new FileNotFoundException("unknown fixture document name");
        return id;
    }

    private static void requireRoot(String id) throws FileNotFoundException {
        if (!ROOT_ID.equals(id)) throw new FileNotFoundException("unknown fixture directory");
    }

    private static FileNotFoundException notFound(IOException error) {
        FileNotFoundException result = new FileNotFoundException(error.getMessage());
        result.initCause(error);
        return result;
    }
}
