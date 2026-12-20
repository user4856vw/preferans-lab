package org.preferanslab;

import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.Process;
import android.os.SystemClock;
import android.provider.DocumentsContract;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.IOException;
import java.util.UUID;

import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class StageOneSafControlledTest {
    private static final String INTERRUPTED_FILE = "interrupted.json";
    private final PortableSafDevice app = new PortableSafDevice();
    private final Uri tree = DocumentsContract.buildTreeDocumentUri(PortableSafFixtureProvider.AUTHORITY,
            PortableSafFixtureProvider.ROOT_ID);

    private Bundle control(String command, Bundle options) {
        Bundle state = app.target.getContentResolver().call(tree, PortableSafFixtureProvider.CONTROL, command, options);
        assertNotNull("Controlled DocumentsProvider returned no state", state);
        return state;
    }

    private Bundle state() { return control("state", null); }

    private void mode(String mode) {
        Bundle options = new Bundle();
        options.putString("mode", mode);
        control("mode", options);
    }

    private void grant(byte[] payload) throws Exception {
        if (!tree.equals(app.storage.remembered())) {
            app.startExport(payload, "grant-" + UUID.randomUUID() + ".json", false);
            app.root(PortableSafFixtureProvider.TITLE);
            app.confirmFolder();
            assertEquals(tree, app.awaitSaved());
        }
        control("reset", null);
    }

    @Test public void providerWritesPersistedGrantAndReplaysImportedDeal() throws Exception {
        byte[] payload = app.completedTraining();
        grant(payload);
        app.startExport(payload, "provider-roundtrip.json", false);
        app.root(PortableSafFixtureProvider.TITLE);
        app.confirmFolder();
        assertEquals(tree, app.awaitSaved());
        assertEquals(tree, new PortableStorage(app.target).remembered());
        Uri file = app.find(tree, "provider-roundtrip.json");
        Bundle observed = state();
        assertEquals(1, observed.getInt("creates"));
        assertEquals(1, observed.getInt("writes"));
        assertEquals(1, observed.getInt("renames"));
        assertTrue("App read both staging and published documents", observed.getInt("reads") >= 2);
        assertArrayEquals(payload, app.read(file));
        app.importFromPicker(PortableSafFixtureProvider.TITLE, null, "provider-roundtrip.json");
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(app.find(tree, PortableSafFixtureProvider.RETAINED)));
    }

    @Test public void collisionsAndAmbiguousResponsesPreserveForeignBytes() throws Exception {
        byte[] payload = app.completedTraining();
        grant(payload);
        Uri retained = app.find(tree, PortableSafFixtureProvider.RETAINED);
        assertThrows(PortableStorage.NameConflict.class, () -> app.storage.publish(tree, "Retained.json", payload));
        assertEquals(0, state().getInt("writes"));
        mode(PortableSafFixtureProvider.ALIAS_CREATE);
        assertThrows(IOException.class, () -> app.storage.publish(tree, "aliased-create.json", payload));
        assertEquals(0, state().getInt("writes"));
        assertEquals(0, state().getInt("deletes"));
        assertNull(app.find(tree, "aliased-create.json"));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(retained));

        mode(PortableSafFixtureProvider.RACE);
        assertThrows(PortableStorage.UnconfirmedPublication.class, () -> app.storage.publish(tree, "raced.json", payload));
        Bundle race = state();
        Uri foreign = DocumentsContract.buildDocumentUriUsingTree(tree, race.getString("raceId"));
        assertEquals(foreign, app.find(tree, "raced.json"));
        assertEquals(1, race.getInt("renames"));
        assertEquals(1, race.getInt("deletes"));
        assertNotEquals(race.getString("raceId"), race.getString("lastDeleted"));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(foreign));

        mode(PortableSafFixtureProvider.AMBIGUOUS);
        assertThrows(PortableStorage.UnconfirmedPublication.class, () -> app.storage.publish(tree, "possibly-published.json", payload));
        assertArrayEquals(payload, app.read(app.find(tree, "possibly-published.json")));
        assertEquals(race.getInt("deletes"), state().getInt("deletes"));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(retained));
        mode(PortableSafFixtureProvider.NORMAL);
        assertArrayEquals(payload, app.read(app.storage.publish(tree, "retry.json", payload)));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(foreign));
    }

    private void assertTreeAccess(int expected) {
        Uri root = DocumentsContract.buildDocumentUriUsingTree(tree, DocumentsContract.getTreeDocumentId(tree));
        for (Uri uri : new Uri[]{tree, root}) {
            for (int mode : new int[]{Intent.FLAG_GRANT_READ_URI_PERMISSION, Intent.FLAG_GRANT_WRITE_URI_PERMISSION}) {
                assertEquals("Fixture access on " + uri + " mode=" + mode, expected,
                        app.target.checkUriPermission(uri, Process.myPid(), Process.myUid(), mode));
            }
        }
    }

    @Test public void unsupportedDescriptorsAndRevokedGrantsFailSafely() throws Exception {
        byte[] payload = app.completedTraining();
        grant(payload);
        mode(PortableSafFixtureProvider.NO_RENAME);
        assertThrows(IOException.class, () -> app.storage.publish(tree, "missing-rename.json", payload));
        assertNull(app.find(tree, "missing-rename.json"));
        assertEquals(0, state().getInt("writes"));
        mode(PortableSafFixtureProvider.PIPE);
        assertThrows(IOException.class, () -> app.storage.publish(tree, "not-syncable.json", payload));
        assertNull(app.find(tree, "not-syncable.json"));
        assertEquals(1, state().getInt("pipes"));
        assertEquals(0, state().getInt("renames"));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(app.find(tree, PortableSafFixtureProvider.RETAINED)));

        // Prove access through the picker before revoking both transient and persisted access.
        mode(PortableSafFixtureProvider.NORMAL);
        app.startExport(payload, "permission-probe.json", false);
        app.root(PortableSafFixtureProvider.TITLE);
        app.confirmFolder();
        assertEquals(tree, app.awaitSaved());
        assertTrue(app.hasPersistentPermission(tree));
        assertTreeAccess(PackageManager.PERMISSION_GRANTED);
        int writes = state().getInt("writes");
        control("revoke", null);
        assertTreeAccess(PackageManager.PERMISSION_DENIED);
        assertFalse("Persisted access survived revocation", app.target.getContentResolver()
                .getPersistedUriPermissions().stream().anyMatch(grant -> tree.equals(grant.getUri())));
        assertNull(app.storage.remembered());
        try {
            app.storage.publish(tree, "revoked.json", payload);
            fail("A revoked tree still allowed a write");
        } catch (IOException | SecurityException expected) { /* SAF can deny the query or reject it without a cursor. */ }
        // New system grant lets the test inspect the previous folder after rejection.
        app.startExport(payload, "renewed.json", false);
        app.root(PortableSafFixtureProvider.TITLE);
        app.confirmFolder();
        assertEquals(tree, app.awaitSaved());
        assertTreeAccess(PackageManager.PERMISSION_GRANTED);
        assertEquals("Only the renewed export may write", writes + 1, state().getInt("writes"));
        assertNull(app.find(tree, "revoked.json"));
        assertArrayEquals(payload, app.read(app.find(tree, "renewed.json")));
        assertArrayEquals(payload, app.read(app.find(tree, "permission-probe.json")));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(app.find(tree, PortableSafFixtureProvider.RETAINED)));
    }

    /** Run separately via the device runner. This test must terminate its own app process. */
    @Test public void interruptAppAtPublicationBoundary() throws Exception {
        byte[] payload = app.completedTraining();
        grant(payload);
        assertEquals(tree, app.storage.remembered());
        mode(PortableSafFixtureProvider.HOLD);
        app.startExport(payload, INTERRUPTED_FILE, true);
        Bundle held = state();
        long deadline = SystemClock.elapsedRealtime() + 15000;
        while (held.getString("heldId") == null && SystemClock.elapsedRealtime() < deadline) {
            SystemClock.sleep(60);
            held = state();
        }
        String stage = held.getString("heldId");
        assertNotNull("Provider did not reach the rename boundary", stage);
        assertTrue("Rename already returned before observation", held.getBoolean("renameHeld"));
        assertEquals(Process.myPid(), held.getInt("heldCallerPid"));
        assertEquals(INTERRUPTED_FILE, held.getString("heldTarget"));
        assertNull(app.find(tree, INTERRUPTED_FILE));
        assertArrayEquals(payload, app.read(DocumentsContract.buildDocumentUriUsingTree(tree, stage)));
        Bundle live = state();
        assertTrue("Rename stopped during staging verification", live.getBoolean("renameHeld"));
        assertEquals(stage, live.getString("heldId"));
        assertEquals(0, live.getInt("deletes"));
        DiagnosticProbe.note("saf-interrupt verified active rename, staged bytes and zero deletions");
        Bundle evidence = new Bundle();
        evidence.putString("wp1_saf_interruption", "staged-and-held");
        evidence.putString("wp1_saf_hold", "live-after-read");
        evidence.putInt("wp1_saf_pid", Process.myPid());
        app.instrumentation.sendStatus(2, evidence);
        Process.killProcess(Process.myPid());
        fail("The application process survived the injected termination");
    }

    @Test public void recoverStagingAfterProcessRestart() throws Exception {
        assertEquals(tree, app.storage.remembered());
        Bundle held = state();
        String id = held.getString("heldId");
        assertNotNull("Run the interruption phase first", id);
        assertTrue(held.getInt("heldCallerPid") > 0);
        assertNotEquals(held.getInt("heldCallerPid"), Process.myPid());
        String temporary = held.getString("doc:" + id);
        DiagnosticProbe.note("saf-restart staged=" + (temporary != null) + " deletes=" + held.getInt("deletes")
                + " originalDeleted=" + id.equals(held.getString("lastDeleted")));
        assertNotNull("Verified staging document must survive interruption", temporary);
        Uri staged = DocumentsContract.buildDocumentUriUsingTree(tree, id);
        assertEquals(staged, app.find(tree, temporary));
        assertNull(app.find(tree, INTERRUPTED_FILE));
        byte[] interrupted = app.read(staged);
        PortableDeal.decode(interrupted);
        mode(PortableSafFixtureProvider.NORMAL);
        Uri recovered = app.storage.publish(tree, INTERRUPTED_FILE, interrupted);
        assertNull(app.find(tree, temporary));
        assertEquals(recovered, app.find(tree, INTERRUPTED_FILE));
        assertArrayEquals(interrupted, app.read(recovered));
        assertEquals(id, state().getString("lastDeleted"));
        assertArrayEquals(PortableSafFixtureProvider.FOREIGN, app.read(app.find(tree, PortableSafFixtureProvider.RETAINED)));
    }
}
