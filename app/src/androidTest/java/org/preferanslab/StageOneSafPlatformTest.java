package org.preferanslab;

import android.net.Uri;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import android.provider.DocumentsContract;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.util.UUID;

import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class StageOneSafPlatformTest {
    @Test public void downloadsPickerRoundTripsAcrossRotation() throws Exception {
        PortableSafDevice app = new PortableSafDevice();
        byte[] payload = app.completedTraining();
        String directory = "PreferansLab-SAF-" + UUID.randomUUID();
        String path = "/sdcard/Download/" + directory;
        String filename = "Проверка.json";
        String previousPool = app.checkpoint();
        Uri tree = null;
        // The Downloads root itself is restricted. Create a fresh disposable child via adb.
        assertEquals("", app.device.executeShellCommand("mkdir " + path).trim());
        try {
            app.preparePortraitArchive();
            app.startExport(payload, filename, false);
            app.downloadChild(directory);
            app.awaitFolder(directory, true);
            app.device.setOrientationLeft();
            app.awaitFolder(directory, false);
            app.confirmFolder();
            tree = app.awaitSaved();
            assertTrue("Expected the system storage provider", "com.android.providers.downloads.documents".equals(tree.getAuthority()) ||
                    "com.android.externalstorage.documents".equals(tree.getAuthority()));
            if ("com.android.externalstorage.documents".equals(tree.getAuthority()))
                assertEquals("primary:Download/" + directory, DocumentsContract.getTreeDocumentId(tree));
            assertArrayEquals(payload, app.read(app.find(tree, filename)));
            assertThrows(PortableStorage.NameConflict.class, () -> app.storage.publish(app.storage.remembered(), filename, payload));
            assertArrayEquals(payload, app.read(app.find(tree, filename)));
            app.preparePortraitArchive();
            app.importFromPicker("Downloads", directory, filename);
            assertEquals(previousPool, app.checkpoint());
        } finally {
            app.device.unfreezeRotation();
            if (tree != null) {
                Uri saved = app.find(tree, filename);
                if (saved != null) android.provider.DocumentsContract.deleteDocument(app.target.getContentResolver(), saved);
                app.release(tree);
            }
            // rmdir only removes our empty fixture and cannot delete any other document.
            app.device.executeShellCommand("rmdir " + path);
        }
    }
}
