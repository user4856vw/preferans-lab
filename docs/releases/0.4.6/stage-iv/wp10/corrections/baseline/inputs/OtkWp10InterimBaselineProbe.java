package org.preferanslab;

import static org.junit.Assert.*;

import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Looper;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.HexFormat;
import java.util.Map;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;
import org.robolectric.shadows.ShadowAlertDialog;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class OtkWp10InterimBaselineProbe {
    private static Context app() {
        return RuntimeEnvironment.getApplication();
    }

    private static SharedPreferences prefs(String name) {
        return app().getSharedPreferences(name,Context.MODE_PRIVATE);
    }

    private static ActivityController<TableActivity> table() {
        return Robolectric.buildActivity(TableActivity.class,
                new Intent(app(),TableActivity.class).putExtra("competitive",true)).setup();
    }

    private static void evidence(String name,JSONObject observation) throws Exception {
        Path out=Path.of(System.getenv("WP10_INTERIM_RESULTS"));
        Files.writeString(out.resolve(name+".json"),observation.toString(2)+"\n");
    }

    private static String hash(String raw) throws Exception {
        if(raw==null)return null;
        return HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256")
                .digest(raw.getBytes(StandardCharsets.UTF_8)));
    }

    private static String source() {
        return prefs(TableActivity.SESSION).getString("state",null);
    }

    private static int counted(JSONObject stats) throws Exception {
        JSONArray groups=stats.getJSONArray("competitive");
        int total=0;
        for(int i=0;i<groups.length();i++)total+=groups.getJSONObject(i).getInt("settled");
        return total;
    }

    private static int unknown(JSONObject stats) throws JSONException {
        return stats.getInt("unidentifiedCurrentLedgerRows");
    }

    private static void settleUnplayed(TableActivity t,long seed) {
        t.paused=true;
        t.awaitingResume=false;
        t.seed=seed;
        t.analysis=123L;
        t.leader=0;
        t.auction.clear();
        t.auction.addAll(Arrays.asList(0,-1,-1));
        t.defence.clear();
        t.load();
        assertEquals(1,t.phase());
        long own=t.model.optLong("own"),first=Long.lowestOneBit(own);
        t.discard=first|Long.lowestOneBit(own&~first);
        t.declared=0;
        t.defence.addAll(Arrays.asList(0,0));
        t.load();
        assertTrue(t.done()&&t.model.optBoolean("unplayed"));
    }

    private static String createCurrentFixture() throws Exception {
        try(ActivityController<TableActivity> controller=table()) {
            TableActivity t=controller.get();
            settleUnplayed(t,2026120603L);
            t.fresh(true);
            settleUnplayed(t,2026120604L);
            assertEquals(2,t.rounds.length());
        }
        String raw=source();
        assertEquals(2,SessionSnapshot.read(raw,0).getJSONArray("rounds").length());
        return raw;
    }

    private static String installMixedLegacyFixture() throws Exception {
        // Both rounds are settled by the application. The older row is
        // projected into the supported pre-ID ledger schema for migration.
        JSONObject v1=new JSONObject(createCurrentFixture()).put("version",1);
        v1.remove("paused");
        JSONObject old=v1.getJSONArray("rounds").getJSONObject(0);
        for(String key:new String[]{"id","profile","bid","declarer","tricks","unplayed","whistMask","category"})
            old.remove(key);
        assertEquals(3,old.length());
        assertTrue(prefs(LabStats.ROUNDS).edit().clear().commit());
        assertTrue(prefs(TableActivity.SESSION).edit().putString("state",v1.toString()).commit());
        return source();
    }

    @Test public void r01ConfirmedCloseKeepsUnclassifiedHistory() throws Exception {
        retirement(true);
    }

    @Test public void r01ConfirmedResetKeepsUnclassifiedHistory() throws Exception {
        retirement(false);
    }

    private void retirement(boolean close) throws Exception {
        String legacy=installMixedLegacyFixture();
        JSONObject before=StatisticsSnapshot.read(app());
        assertEquals(1,unknown(before));
        assertEquals(1,counted(before));
        JSONObject normalized=SessionSnapshot.read(legacy,0);
        assertEquals(2,normalized.getJSONArray("rounds").length());
        assertEquals(1,new JSONObject(legacy).getInt("version"));

        assertTrue(prefs(LabStats.TRAINING).edit().putLong("training/closed/sessions",7L).commit());
        Map<String,?> training=prefs(LabStats.TRAINING).getAll();
        Map<String,?> archive=prefs(DealArchive.STORE).getAll();
        JSONObject observed;
        try(ActivityController<TableActivity> controller=table()) {
            TableActivity t=controller.get();
            assertTrue(t.sessionReady&&t.done());
            assertEquals(normalized.getJSONArray("rounds").toString(),t.rounds.toString());
            String restored=source();
            assertEquals(2,new JSONObject(restored).getInt("version"));
            assertEquals(1,prefs(LabStats.ROUNDS).getAll().size());
            if(close)t.confirmClosePool();else t.confirmNewPool();
            AlertDialog dialog=ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(dialog.isShowing());
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
            Shadows.shadowOf(Looper.getMainLooper()).idle();
            String after=source();
            JSONObject finalStats=StatisticsSnapshot.read(app());
            observed=new JSONObject().put("action",close?"confirmedClose":"confirmedReset")
                .put("legacySnapshotSha256",hash(legacy)).put("restoredSnapshotSha256",hash(restored))
                .put("afterSnapshotSha256",after==null?JSONObject.NULL:hash(after))
                .put("legacyRowsBefore",unknown(before)).put("legacyCurrentRowsAfter",unknown(finalStats))
                .put("identifiedRowsBefore",counted(before)).put("identifiedRowsAfter",counted(finalStats))
                .put("indexEntriesAfter",prefs(LabStats.ROUNDS).getAll().size())
                .put("activeSnapshotRemoved",after==null).put("activityFinishing",t.isFinishing())
                .put("trainingUnchanged",training.equals(prefs(LabStats.TRAINING).getAll()))
                .put("dealArchiveUnchanged",archive.equals(prefs(DealArchive.STORE).getAll()));
            if(close) {
                assertTrue(t.isFinishing());
                assertNull(after);
            } else {
                assertNotNull(after);
                JSONObject reset=SessionSnapshot.read(after,0);
                assertEquals(0,reset.getJSONArray("rounds").length());
                assertEquals(1,reset.getInt("number"));
                assertFalse(reset.getBoolean("recorded"));
                observed.put("resetDeal",reset.getInt("number")).put("resetLedgerRows",0);
            }
            evidence(close?"R01-close":"R01-reset",observed);
            assertEquals(1,counted(finalStats));
            assertEquals(training,prefs(LabStats.TRAINING).getAll());
            assertEquals(archive,prefs(DealArchive.STORE).getAll());
        }
        // The baseline has no historical unclassified ledger. A correction
        // would assert the total across the current and retired ledgers.
        assertEquals("Unclassified history disappears from statistics after "+observed.getString("action"),
                1,observed.getInt("legacyCurrentRowsAfter"));
    }

    private static JSONObject row(String id,String category,int number) throws Exception {
        return new JSONObject().put("number",number).put("contract","6 ♠").put("id",id)
            .put("profile",0).put("bid",0).put("declarer",0)
            .put("tricks",new JSONArray(new int[]{6,2,2})).put("unplayed",false).put("whistMask",6)
            .put("category",category).put("settlement",new JSONObject()
                .put("pool",new JSONArray(new int[]{2,0,0})).put("mountain",new JSONArray(new int[]{0,0,0}))
                .put("whists",new JSONArray("[[0,0,0],[4,0,0],[4,0,0]]")));
    }

    @Test public void r02ConflictingFreshDuplicateRejectsWholeTransaction() throws Exception {
        assertTrue(LabStats.recordRound(app(),row("c:1","manual",1)));
        Map<String,?> before=prefs(LabStats.ROUNDS).getAll();
        assertFalse(before.containsKey("0:c:2"));
        JSONArray batch=new JSONArray().put(row("c:2","manual",2)).put(row("c:3","assisted",3))
                .put(row("c:2","auto",2));
        boolean accepted=LabStats.recordRounds(app(),batch);
        Map<String,?> after=prefs(LabStats.ROUNDS).getAll();
        String selected=(String)after.get("0:c:2");
        evidence("R02-conflict",new JSONObject().put("returnedSuccess",accepted)
                .put("indexSizeBefore",before.size()).put("indexSizeAfter",after.size())
                .put("existingEntryUnchanged",before.get("0:c:1").equals(after.get("0:c:1")))
                .put("unrelatedEntryWritten",after.containsKey("0:c:3"))
                .put("storedConflictingCategory",selected==null?JSONObject.NULL:new JSONObject(selected).getString("category"))
                .put("indexUnchanged",before.equals(after)));
        assertFalse("Same-batch conflicting key must reject the entire transaction",accepted);
        assertEquals(before,after);
    }

    @Test public void r02IdenticalDuplicateAndUnrelatedRowAreIdempotent() throws Exception {
        JSONObject identical=row("d:1","manual",1), unrelated=row("d:2","assisted",2);
        JSONArray batch=new JSONArray().put(identical).put(unrelated).put(new JSONObject(identical.toString()));
        assertTrue(LabStats.recordRounds(app(),batch));
        Map<String,?> first=prefs(LabStats.ROUNDS).getAll();
        assertEquals(2,first.size());
        assertEquals(identical.toString(),first.get("0:d:1"));
        assertEquals(unrelated.toString(),first.get("0:d:2"));
        assertTrue(LabStats.recordRounds(app(),batch));
        assertEquals(first,prefs(LabStats.ROUNDS).getAll());
        evidence("R02-identical",new JSONObject().put("distinctEntries",first.size()).put("idempotent",true));
    }

    @Test public void r02CanonicalRestoreRejectsDuplicateBeforeIndexAndAcceptsValidLedger() throws Exception {
        String canonical=createCurrentFixture();
        JSONObject duplicate=new JSONObject(canonical);
        JSONArray rounds=duplicate.getJSONArray("rounds");
        rounds.getJSONObject(1).put("id",rounds.getJSONObject(0).getString("id"));
        JSONException rejected=assertThrows(JSONException.class,()->SessionSnapshot.read(duplicate.toString(),0));
        assertTrue(rejected.getMessage().contains("repeated deal identity"));
        assertTrue(prefs(LabStats.ROUNDS).edit().clear().commit());
        assertTrue(prefs(TableActivity.SESSION).edit().putString("state",duplicate.toString()).commit());
        try(ActivityController<TableActivity> controller=table()) {
            assertFalse(controller.get().sessionReady);
            assertNull(controller.get().model);
            assertEquals(duplicate.toString(),source());
            assertTrue(prefs(LabStats.ROUNDS).getAll().isEmpty());
        }
        assertTrue(prefs(TableActivity.SESSION).edit().putString("state",canonical).commit());
        try(ActivityController<TableActivity> controller=table()) {
            assertTrue(controller.get().sessionReady&&controller.get().done());
            assertEquals(2,controller.get().rounds.length());
            assertEquals(2,prefs(LabStats.ROUNDS).getAll().size());
            assertEquals(2,counted(StatisticsSnapshot.read(app())));
        }
        evidence("R02-canonical",new JSONObject().put("malformedRejectedBeforeIndex",true)
                .put("invalidSnapshotRetained",true).put("validLedgerRoundCount",2)
                .put("validIndexedCount",prefs(LabStats.ROUNDS).getAll().size()));
    }
}
