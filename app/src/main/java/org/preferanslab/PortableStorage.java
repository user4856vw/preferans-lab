package org.preferanslab;

import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.UriPermission;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;

import java.io.IOException;
import java.io.InputStream;
import java.util.Arrays;
import java.util.UUID;

final class PortableStorage {
    private static final String STORE = "portable_deal_storage_v1";
    private static final String DIRECTORY = "directory";
    private static final int ACCESS = Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION;
    private static final String STAGE_PREFIX = "PreferansLab-export-";
    private static final String STAGE_SUFFIX = ".pending.json";
    private final ContentResolver resolver;
    private final SharedPreferences preferences;

    PortableStorage(Context context) {
        resolver = context.getContentResolver();
        preferences = context.getSharedPreferences(STORE, Context.MODE_PRIVATE);
    }

    Uri remembered() {
        String raw = preferences.getString(DIRECTORY, null);
        if (raw == null) return null;
        Uri directory = Uri.parse(raw);
        for (UriPermission grant : resolver.getPersistedUriPermissions())
            if (grant.getUri().equals(directory) && grant.isReadPermission() && grant.isWritePermission()) return directory;
        forget(directory);
        return null;
    }

    void remember(Uri directory, int flags) {
        if (!DocumentsContract.isTreeUri(directory) || (flags & ACCESS) != ACCESS) return;
        try {
            resolver.takePersistableUriPermission(directory, ACCESS);
            preferences.edit().putString(DIRECTORY, directory.toString()).apply();
        } catch (SecurityException unavailable) {
            // Some document providers grant access only for the current picker session.
        }
    }

    void forget(Uri directory) {
        if (directory != null && directory.toString().equals(preferences.getString(DIRECTORY, null)))
            preferences.edit().remove(DIRECTORY).apply();
    }

    String location(Uri directory) throws IOException {
        return name(root(directory)) + "\n" + directory;
    }

    PortableDeal importFile(Uri document) throws IOException, org.json.JSONException {
        try (InputStream input = resolver.openInputStream(document)) {
            return PortableDeal.decode(PortableDeal.read(input));
        }
    }

    static String filename(String requested) throws IOException {
        String name = requested.trim();
        if (name.isEmpty() || name.length() > 84 || name.startsWith(".") || name.startsWith(STAGE_PREFIX) ||
                name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.chars().anyMatch(Character::isISOControl))
            throw new IOException("invalid filename");
        return name.endsWith(".json") ? name : name + ".json";
    }

    Uri publish(Uri directory, String name, byte[] payload) throws IOException {
        Uri parent = root(directory);
        if ((flags(parent) & Document.FLAG_DIR_SUPPORTS_CREATE) == 0) throw new IOException("directory is read-only");
        String key = "pending:" + directory;
        return publish(new Tree(directory, parent), preferences, key, name, payload);
    }

    /** One transaction in the provider tree. The journal only names our uniquely named staging document. */
    static synchronized Uri publish(DocumentTree tree, SharedPreferences journal, String key, String requested,
                                    byte[] payload) throws IOException {
        if (payload.length > PortableDeal.MAX_BYTES) throw new IOException("portable file exceeds limit");
        String target = filename(requested);
        recoverPending(tree, journal, key);
        if (tree.find(target) != null) throw new NameConflict();
        String temporary = STAGE_PREFIX + UUID.randomUUID() + STAGE_SUFFIX;
        if (!journal.edit().putString(key, temporary).commit()) throw new IOException("cannot start document recovery journal");
        Uri staged = null;
        boolean published = false;
        try {
            staged = tree.create(temporary);
            if (staged == null || !temporary.equals(tree.name(staged))) throw new IOException("provider cannot create a recovery document");
            tree.write(staged, payload);
            if (!Arrays.equals(payload, tree.read(staged))) throw new IOException("staged file verification failed");
            if (tree.find(target) != null) throw new NameConflict();
            Uri result = tree.rename(staged, target);
            if (result == null) throw new IOException("provider could not publish the file");
            staged = result;
            if (!target.equals(tree.name(result)) || !Arrays.equals(payload, tree.read(result)))
                throw new IOException("published file verification failed");
            published = true;
            journal.edit().remove(key).commit();
            return result;
        } catch (IOException | RuntimeException failure) {
            if (!published && staged != null) {
                try { tree.delete(staged); }
                catch (IOException | RuntimeException cleanup) { failure.addSuppressed(cleanup); }
            }
            // If cleanup or the provider died, a later save in this directory
            // reclaims the temporary name. A renamed complete file stays intact.
            throw failure;
        }
    }

    private static void recoverPending(DocumentTree tree, SharedPreferences journal, String key) throws IOException {
        String temporary = journal.getString(key, null);
        if (temporary == null) return;
        if (!temporary.matches(STAGE_PREFIX + "[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}\\.pending\\.json"))
            throw new IOException("invalid document recovery record");
        Uri staged = tree.find(temporary);
        if (staged != null) tree.delete(staged);
        if (!journal.edit().remove(key).commit()) throw new IOException("cannot clear document recovery journal");
    }

    static final class NameConflict extends IOException {
        NameConflict() { super("document name already exists"); }
    }

    interface DocumentTree {
        Uri find(String name) throws IOException;
        Uri create(String name) throws IOException;
        String name(Uri file) throws IOException;
        void write(Uri file, byte[] payload) throws IOException;
        byte[] read(Uri file) throws IOException;
        Uri rename(Uri file, String name) throws IOException;
        void delete(Uri file) throws IOException;
    }

    private static Uri root(Uri directory) throws IOException {
        if (!DocumentsContract.isTreeUri(directory)) throw new IOException("invalid directory");
        return DocumentsContract.buildDocumentUriUsingTree(directory, DocumentsContract.getTreeDocumentId(directory));
    }

    private String name(Uri file) throws IOException {
        try (Cursor cursor = resolver.query(file, new String[]{Document.COLUMN_DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst() && !cursor.isNull(0)) return cursor.getString(0);
            throw new IOException("document name unavailable");
        }
    }

    private int flags(Uri file) throws IOException {
        try (Cursor cursor = resolver.query(file, new String[]{Document.COLUMN_FLAGS}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) return cursor.getInt(0);
            throw new IOException("document capabilities unavailable");
        }
    }

    private final class Tree implements DocumentTree {
        private final Uri directory, parent;

        Tree(Uri directory, Uri parent) { this.directory = directory; this.parent = parent; }

        @Override public Uri find(String name) throws IOException {
            Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(directory, DocumentsContract.getTreeDocumentId(directory));
            try (Cursor cursor = resolver.query(children, new String[]{Document.COLUMN_DISPLAY_NAME, Document.COLUMN_DOCUMENT_ID},
                    null, null, null)) {
                if (cursor == null) throw new IOException("cannot list the selected directory");
                while (cursor.moveToNext())
                    if (name.equalsIgnoreCase(cursor.getString(0))) return DocumentsContract.buildDocumentUriUsingTree(directory, cursor.getString(1));
            }
            return null;
        }

        @Override public Uri create(String name) throws IOException {
            return DocumentsContract.createDocument(resolver, parent, "application/json", name);
        }

        @Override public String name(Uri file) throws IOException { return PortableStorage.this.name(file); }

        @Override public void write(Uri file, byte[] payload) throws IOException {
            int requiredFlags = Document.FLAG_SUPPORTS_WRITE | Document.FLAG_SUPPORTS_DELETE | Document.FLAG_SUPPORTS_RENAME;
            if ((flags(file) & requiredFlags) != requiredFlags) throw new IOException("provider cannot safely publish staged files");
            ParcelFileDescriptor descriptor = resolver.openFileDescriptor(file, "w");
            if (descriptor == null) throw new IOException("cannot open the staging file");
            try (ParcelFileDescriptor.AutoCloseOutputStream output = new ParcelFileDescriptor.AutoCloseOutputStream(descriptor)) {
                output.write(payload);
                output.flush();
                output.getFD().sync();
            }
        }

        @Override public byte[] read(Uri file) throws IOException {
            try (InputStream input = resolver.openInputStream(file)) { return PortableDeal.read(input); }
        }

        @Override public Uri rename(Uri file, String name) throws IOException {
            return DocumentsContract.renameDocument(resolver, file, name);
        }

        @Override public void delete(Uri file) throws IOException {
            if (!DocumentsContract.deleteDocument(resolver, file)) throw new IOException("cannot remove the staging file");
        }
    }
}
