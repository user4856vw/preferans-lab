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
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.UUID;

final class PortableStorage {
    private static final String STORE = "portable_deal_storage_v1";
    private static final String DIRECTORY = "directory";
    private static final int ACCESS = Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION;
    static final int MAX_FILENAME_LENGTH = 84;
    enum Format {
        JSON(".json","application/json"), CSV(".csv","text/csv"), TEXT(".txt","text/plain");
        final String suffix,mime;
        Format(String suffix,String mime) {this.suffix=suffix;this.mime=mime;}
    }
    private static final String STAGE_PREFIX = "PreferansLab-export-";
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
        return PortableDeal.decodeDocument(readDocument(document));
    }

    org.json.JSONObject readDocument(Uri document) throws IOException, org.json.JSONException {
        if (!ContentResolver.SCHEME_CONTENT.equals(document.getScheme())) throw new IOException("invalid document URI");
        try (InputStream input = resolver.openInputStream(document)) {
            return PortableDeal.parseDocument(PortableDeal.read(input));
        }
    }

    static String filename(String requested) throws IOException {
        return filename(requested,Format.JSON);
    }

    static String filename(String requested,Format format) throws IOException {
        if (requested == null || requested.chars().anyMatch(Character::isISOControl) ||
                !StandardCharsets.UTF_8.newEncoder().canEncode(requested)) throw new IOException("invalid filename");
        String name = requested.trim();
        if (name.isEmpty() || name.startsWith(".") || name.regionMatches(true, 0, STAGE_PREFIX, 0, STAGE_PREFIX.length()) ||
                name.indexOf('/') >= 0 || name.indexOf('\\') >= 0)
            throw new IOException("invalid filename");
        String suffix=format.suffix;
        if (!name.regionMatches(true,name.length()-suffix.length(),suffix,0,suffix.length()))
            name += suffix;
        if (name.length() > MAX_FILENAME_LENGTH) throw new FilenameTooLong();
        return name;
    }

    Uri publish(Uri directory, String name, byte[] payload) throws IOException {
        return publish(directory,name,payload,Format.JSON);
    }

    Uri publish(Uri directory, String name, byte[] payload, Format format) throws IOException {
        Uri parent = root(directory);
        if ((flags(parent) & Document.FLAG_DIR_SUPPORTS_CREATE) == 0) throw new IOException("directory is read-only");
        String key = "pending:" + directory;
        return publish(new Tree(directory,parent,format),preferences,key,name,payload,format);
    }

    /** Stage in the selected tree and verify publication. The provider owns rename semantics. */
    static synchronized Uri publish(DocumentTree tree, SharedPreferences journal, String key, String requested,
                                    byte[] payload) throws IOException {
        return publish(tree,journal,key,requested,payload,Format.JSON);
    }

    static synchronized Uri publish(DocumentTree tree,SharedPreferences journal,String key,String requested,
                                    byte[] payload,Format format) throws IOException {
        if (payload.length > PortableDeal.MAX_BYTES) throw new IOException("portable file exceeds limit");
        String target = filename(requested,format);
        recoverPending(tree, journal, key);
        if (tree.find(target) != null) throw new NameConflict();
        String temporary = STAGE_PREFIX + UUID.randomUUID() + ".pending" + format.suffix;
        if (tree.find(temporary) != null) throw new IOException("staging name already exists");
        if (!journal.edit().putString(key, temporary).commit()) throw new IOException("cannot start document recovery journal");
        Uri staged = null;
        try {
            Uri created = tree.create(temporary);
            if (created == null || !created.equals(tree.find(temporary)) || !temporary.equals(tree.name(created)))
                throw new IOException("provider cannot identify the staging document");
            staged = created;
            if (!journal.edit().putString(documentKey(key), staged.toString()).commit())
                throw new IOException("cannot record the staging document identity");
            tree.write(staged, payload);
            if (!Arrays.equals(payload, tree.read(staged))) throw new IOException("staged file verification failed");
            if (tree.find(target) != null) throw new NameConflict();
            Uri result = publishStaged(tree, staged, temporary, target, payload);
            journal.edit().remove(key).remove(documentKey(key)).commit();
            return result;
        } catch (IOException | RuntimeException failure) {
            try { deleteOwnedStage(tree, temporary, staged); }
            catch (IOException | RuntimeException cleanup) { failure.addSuppressed(cleanup); }
            throw failure;
        }
    }

    private static Uri publishStaged(DocumentTree tree, Uri staged, String temporary, String target, byte[] payload)
            throws IOException {
        try {
            Uri result = tree.rename(staged, target);
            if (result == null || tree.find(temporary) != null || !result.equals(tree.find(target)) ||
                    !target.equals(tree.name(result)) || !Arrays.equals(payload, tree.read(result)))
                throw new IOException("provider response does not verify the published file");
            return result;
        } catch (IOException failure) {
            throw new UnconfirmedPublication(failure);
        }
    }

    private static String documentKey(String key) { return key + ":document"; }

    private static void recoverPending(DocumentTree tree, SharedPreferences journal, String key) throws IOException {
        String temporary = journal.getString(key, null);
        if (temporary == null) return;
        if (!temporary.matches(STAGE_PREFIX + "[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}\\.pending\\.(json|csv|txt)"))
            throw new IOException("invalid document recovery record");
        String identity = journal.getString(documentKey(key), null);
        // A name alone, including a reservation written before create, does not identify a document.
        if (identity != null) deleteOwnedStage(tree, temporary, Uri.parse(identity));
        if (!journal.edit().remove(key).remove(documentKey(key)).commit()) throw new IOException("cannot clear document recovery journal");
    }

    private static void deleteOwnedStage(DocumentTree tree, String temporary, Uri identity) throws IOException {
        // Some providers change the ID on rename, and their returned URI could be unrelated.
        // Delete only the original document while it still has its exact staging name.
        if (identity != null && identity.equals(tree.find(temporary)) && temporary.equals(tree.name(identity)))
            tree.delete(identity);
    }

    static final class FilenameTooLong extends IOException {
        FilenameTooLong() { super("filename exceeds " + MAX_FILENAME_LENGTH + " UTF-16 code units including .json"); }
    }

    static final class UnconfirmedPublication extends IOException {
        UnconfirmedPublication(IOException failure) { super("provider could not confirm publication", failure); }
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
        if (!ContentResolver.SCHEME_CONTENT.equals(directory.getScheme()) || !DocumentsContract.isTreeUri(directory))
            throw new IOException("invalid directory");
        return DocumentsContract.buildDocumentUriUsingTree(directory, DocumentsContract.getTreeDocumentId(directory));
    }

    private String name(Uri file) throws IOException {
        try (Cursor cursor = resolver.query(file, new String[]{Document.COLUMN_DISPLAY_NAME}, null, null)) {
            if (cursor != null && cursor.moveToFirst() && !cursor.isNull(0)) return cursor.getString(0);
            throw new IOException("document name unavailable");
        }
    }

    private int flags(Uri file) throws IOException {
        try (Cursor cursor = resolver.query(file, new String[]{Document.COLUMN_FLAGS}, null, null)) {
            if (cursor != null && cursor.moveToFirst()) return cursor.getInt(0);
            throw new IOException("document capabilities unavailable");
        }
    }

    private final class Tree implements DocumentTree {
        private final Uri directory, parent;
        private final Format format;

        Tree(Uri directory,Uri parent,Format format) {
            this.directory=directory;
            this.parent=parent;
            this.format=format;
        }

        @Override public Uri find(String name) throws IOException {
            Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(directory, DocumentsContract.getTreeDocumentId(directory));
            try (Cursor cursor = resolver.query(children, new String[]{Document.COLUMN_DISPLAY_NAME, Document.COLUMN_DOCUMENT_ID},
                    null, null)) {
                if (cursor == null) throw new IOException("cannot list the selected directory");
                Uri found = null;
                while (cursor.moveToNext()) {
                    if (!name.equalsIgnoreCase(cursor.getString(0))) continue;
                    if (found != null) throw new IOException("provider returned an ambiguous document name");
                    found = DocumentsContract.buildDocumentUriUsingTree(directory, cursor.getString(1));
                }
                return found;
            }
        }

        @Override public Uri create(String name) throws IOException {
            return DocumentsContract.createDocument(resolver,parent,format.mime,name);
        }

        @Override public String name(Uri file) throws IOException { return PortableStorage.this.name(file); }

        @Override public void write(Uri file, byte[] payload) throws IOException {
            int requiredFlags = Document.FLAG_SUPPORTS_WRITE | Document.FLAG_SUPPORTS_DELETE | Document.FLAG_SUPPORTS_RENAME;
            int capabilities = flags(file);
            if ((capabilities & requiredFlags) != requiredFlags || (capabilities & Document.FLAG_VIRTUAL_DOCUMENT) != 0)
                throw new IOException("provider cannot safely publish staged files");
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
