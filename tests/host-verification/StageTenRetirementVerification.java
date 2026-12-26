package org.preferanslab;

import static org.junit.Assert.*;

import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Looper;

import org.json.JSONArray;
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

import java.lang.reflect.Proxy;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.TreeMap;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageTenRetirementVerification {
    static Context app(){return RuntimeEnvironment.getApplication();}
    static SharedPreferences prefs(String name){return app().getSharedPreferences(name,0);}
    static SharedPreferences session(int profile){return prefs(CompetitiveSessionStore.name(profile));}

    static ActivityController<TableActivity> table(int profile) {
        return Robolectric.buildActivity(TableActivity.class,new Intent(app(),TableActivity.class)
                .putExtra("competitive",true).putExtra("profile",profile)).setup();
    }

    private static void settle(TableActivity t,long seed) {
        t.paused=true;t.awaitingResume=false;t.seed=seed;t.analysis=123;t.leader=0;
        t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));t.load();
        assertEquals(1,t.phase());
        long own=t.model.optLong("own"),first=Long.lowestOneBit(own);
        t.discard=first|Long.lowestOneBit(own&~first);
        t.declared=0;t.defence.addAll(Arrays.asList(0,0));t.load();
        assertTrue(t.done()&&t.model.optBoolean("unplayed"));
    }

    static void installLegacy(int profile,boolean mixed) throws Exception {
        try(ActivityController<TableActivity> screen=table(profile)) {
            settle(screen.get(),2026120603L);
            screen.get().fresh(true);
            settle(screen.get(),2026120604L);
        }
        JSONObject fixture=new JSONObject(raw(profile)).put("version",1);
        fixture.remove("opponentPolicyVersion");fixture.remove("paused");
        JSONArray ledger=fixture.getJSONArray("rounds");
        assertEquals(2,ledger.length());
        for(int i=0;i<(mixed?1:2);i++) {
            JSONObject old=ledger.getJSONObject(i);
            String key=StatisticsSnapshot.roundKey(old);
            assertTrue(prefs(LabStats.ROUNDS).edit().remove(key).commit());
            for(String field:new String[]{"id","profile","bid","declarer","tricks","unplayed","whistMask","category"})
                old.remove(field);
        }
        assertTrue(session(profile).edit().putString(CompetitiveSessionStore.STATE,fixture.toString()).commit());
        SessionSnapshot.read(raw(profile),profile);
    }

    static String raw(int profile) {return session(profile).getString(CompetitiveSessionStore.STATE,null);}

    static Map<String,String> receipts(int profile) {
        Map<String,String> records=new TreeMap<>();
        for(Map.Entry<String,?> item:session(profile).getAll().entrySet())
            if(item.getKey().startsWith(CompetitiveSessionStore.RETIRED_PREFIX))
                records.put(item.getKey(),(String)item.getValue());
        return records;
    }

    static void confirm(TableActivity t,boolean close) {
        if(close)t.confirmClosePool();else t.confirmNewPool();
        AlertDialog dialog=ShadowAlertDialog.getLatestAlertDialog();
        assertTrue(dialog.isShowing());
        assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
        Shadows.shadowOf(Looper.getMainLooper()).idle();
    }

    static void assertCounts(int active,int retired,int identified) throws Exception {
        JSONObject stats=StatisticsSnapshot.read(app());
        assertEquals(active,stats.getInt("unidentifiedCurrentLedgerRows"));
        assertEquals(retired,stats.getLong("unidentifiedRetiredLedgerRows"));
        JSONArray groups=stats.getJSONArray("competitive");
        int found=0;
        for(int i=0;i<groups.length();i++)found+=groups.getJSONObject(i).getInt("settled");
        assertEquals(identified,found);
    }

    private static void log(String file,JSONObject result) throws Exception {
        String dir=System.getenv("ATOMIC_EVIDENCE_DIR");
        if(dir==null)dir=System.getenv("PREFERANS_WP10_CORRECT_EVIDENCE");
        if(dir!=null)Files.writeString(Path.of(dir,"wp10-correct-"+file+".json"),result.toString(2)+"\n");
    }

    static Path preferencesXml(String name) {
        return Path.of(app().getApplicationInfo().dataDir,"shared_prefs",name+".xml");
    }

    @Test public void confirmedClosePreservesExactUnclassifiedRowsAcrossReopen() throws Exception {
        retirement(true);
    }

    @Test public void confirmedResetPreservesExactUnclassifiedRowsAcrossReopen() throws Exception {
        retirement(false);
    }

    private void retirement(boolean close) throws Exception {
        installLegacy(0,true);
        assertCounts(1,0,1);
        assertTrue(prefs(LabStats.TRAINING).edit().putLong("training/closed/sessions",13L).commit());
        assertTrue(prefs(DealArchive.STORE).edit().putString("preceding","saved archive fixture").commit());
        byte[] training=Files.readAllBytes(preferencesXml(LabStats.TRAINING));
        byte[] archive=Files.readAllBytes(preferencesXml(DealArchive.STORE));
        Map<String,String> records;
        try(ActivityController<TableActivity> screen=table(0)) {
            TableActivity t=screen.get();
            assertTrue(t.sessionReady&&t.done());
            String source=raw(0);
            JSONObject unclassified=SessionSnapshot.read(source,0).getJSONArray("rounds").getJSONObject(0);
            long started=System.nanoTime();
            confirm(t,close);
            long wall=System.nanoTime()-started;
            assertEquals(close,t.isFinishing());
            if(close)assertNull(raw(0));
            else {
                assertNotNull(raw(0));
                assertEquals(1,t.dealNumber);
                assertEquals(0,t.phase());
                assertEquals(0,SessionSnapshot.read(raw(0),0).getJSONArray("rounds").length());
            }
            records=receipts(0);
            assertEquals(1,records.size());
            JSONObject receipt=new JSONObject(records.values().iterator().next());
            assertEquals(close?"close":"reset",receipt.getString("operation"));
            assertEquals(PairedExperimentArchive.hash(source),receipt.getString("sourceSnapshotSha256"));
            assertEquals(new JSONObject(source).getInt("version"),receipt.getInt("sourceSnapshotVersion"));
            assertEquals(new JSONArray().put(unclassified).toString(),receipt.getJSONArray("rows").toString());
            assertEquals(3,receipt.getJSONArray("rows").getJSONObject(0).length());
            assertCounts(0,1,1);
            // A stale callback cannot retire the previous state again.
            if(close)t.endPool();
            assertEquals(records,receipts(0));
            log(close?"R01-close":"R01-reset",new JSONObject().put("receipt",receipt)
                    .put("before",new int[]{1,0,1}).put("after",new int[]{0,1,1})
                    .put("hostConfirmationWallNs",wall).put("receiptBytes",receipt.toString().getBytes(
                        java.nio.charset.StandardCharsets.UTF_8).length));
        }
        for(int repeat=0;repeat<2;repeat++)try(ActivityController<TableActivity> screen=table(0)) {
            assertTrue(screen.get().sessionReady);
            assertCounts(0,1,1);
            assertEquals(records,receipts(0));
        }
        assertArrayEquals(training,Files.readAllBytes(preferencesXml(LabStats.TRAINING)));
        assertArrayEquals(archive,Files.readAllBytes(preferencesXml(DealArchive.STORE)));
    }

    @Test public void failedCloseRestoresPreferenceCacheAndKeepsPoolUsable() throws Exception {
        failedRetirement(true);
    }

    @Test public void failedResetRestoresPreferenceCacheAndKeepsPoolUsable() throws Exception {
        failedRetirement(false);
    }

    private void failedRetirement(boolean close) throws Exception {
        installLegacy(0,true);
        try(ActivityController<TableActivity> screen=table(0)) {
            TableActivity t=screen.get();
            assertTrue(t.sessionReady&&t.done());
            assertTrue(prefs(LabStats.ROUNDS).edit().clear().commit());
            assertTrue(prefs(LabStats.ROUNDS).getAll().isEmpty());
            assertCounts(1,0,1);
            Map<String,?> before=session(0).getAll();
            String active=raw(0),model=t.model.toString();
            Path file=preferencesXml(CompetitiveSessionStore.name(0));
            byte[] activeXml=Files.readAllBytes(file);
            AtomicBoolean pendingWasVisible=new AtomicBoolean();
            SharedPreferences.OnSharedPreferenceChangeListener observer=(store,key)->{
                if(store.getAll().keySet().stream().anyMatch(k->k.startsWith(CompetitiveSessionStore.RETIRED_PREFIX)))
                    pendingWasVisible.set(true);
            };
            session(0).registerOnSharedPreferenceChangeListener(observer);
            try(WriteObstruction obstacle=new WriteObstruction(file)) {
                confirm(t,close);
                assertFalse(t.isFinishing());
                assertTrue(t.sessionReady&&t.done());
                assertEquals(model,t.model.toString());
                assertEquals(before,session(0).getAll());
                assertTrue(receipts(0).isEmpty());
                assertEquals(active,raw(0));
                assertEquals(1,prefs(LabStats.ROUNDS).getAll().size());
                assertCounts(1,0,1); // Identified index and active ledger overlap after the interruption.
                assertArrayEquals(activeXml,Files.readAllBytes(obstacle.held));
            } finally {session(0).unregisterOnSharedPreferenceChangeListener(observer);}
            assertTrue("The failed commit updated the process cache before compensation",pendingWasVisible.get());
            assertArrayEquals(activeXml,Files.readAllBytes(file));
            confirm(t,close);
            assertCounts(0,1,1);
            assertEquals(1,receipts(0).size());
            log(close?"R01-close-fault":"R01-reset-fault",new JSONObject()
                .put("failedWriteChangedCache",true).put("cacheAndCommittedXmlRestored",true)
                .put("identifiedIndexCommittedFirst",true).put("retiredOnceOnRetry",true));
        }
    }

    // Keep the original file aside while the Android writer faces an actual
    // file/directory conflict at its base and backup paths.
    private static final class WriteObstruction implements AutoCloseable {
        final Path file,backup,held,blocker;
        WriteObstruction(Path file) throws Exception {
            this.file=file;
            backup=file.resolveSibling(file.getFileName()+".bak");
            assertFalse(Files.exists(backup));
            held=Files.createTempDirectory(file.getParent(),"retirement-fixture-").resolve("previous.xml");
            Files.move(file,held);
            Files.createDirectory(file);
            blocker=Files.writeString(file.resolve("obstruction"),"disposable test");
            Files.createDirectory(backup);
        }
        @Override public void close() throws Exception {
            Files.delete(blocker);
            Files.delete(file);
            Files.delete(backup);
            Files.move(held,file);
            Files.delete(held.getParent());
        }
    }

    @Test public void conflictingIdentifiedIndexBlocksRetirementWithoutLosingLegacyRows() throws Exception {
        installLegacy(0,true);
        try(ActivityController<TableActivity> screen=table(0)) {
            TableActivity t=screen.get();
            assertTrue(t.sessionReady&&t.done());
            JSONObject known=t.rounds.getJSONObject(1);
            String key=StatisticsSnapshot.roundKey(known);
            String conflicting=new JSONObject(known.toString()).put("category","auto").toString();
            assertTrue(prefs(LabStats.ROUNDS).edit().putString(key,conflicting).commit());
            String source=raw(0);
            byte[] xml=Files.readAllBytes(preferencesXml(CompetitiveSessionStore.name(0)));
            confirm(t,true);
            assertFalse(t.isFinishing());
            assertTrue(t.sessionReady&&t.done());
            assertEquals(source,raw(0));
            assertArrayEquals(xml,Files.readAllBytes(preferencesXml(CompetitiveSessionStore.name(0))));
            assertEquals(conflicting,prefs(LabStats.ROUNDS).getString(key,null));
            assertTrue(receipts(0).isEmpty());
            assertCounts(1,0,1);
        }
    }

    @Test public void independentRetirementsKeepIdenticalRowsSeparateAndIsolateConventions() throws Exception {
        installLegacy(1,false);
        String other=raw(1);
        byte[] otherXml=Files.readAllBytes(preferencesXml(CompetitiveSessionStore.name(1)));
        for(int attempt=0;attempt<2;attempt++) {
            installLegacy(0,false);
            try(ActivityController<TableActivity> screen=table(0)){confirm(screen.get(),true);}
            assertNull(raw(0));
        }
        Map<String,String> history=receipts(0);
        assertEquals(2,history.size());
        var values=history.values().iterator();
        JSONObject first=new JSONObject(values.next()), second=new JSONObject(values.next());
        assertEquals(first.getJSONArray("rows").toString(),second.getJSONArray("rows").toString());
        assertNotEquals(first.getString("id"),second.getString("id"));
        assertCounts(2,4,0);
        assertEquals(other,raw(1));
        assertArrayEquals(otherXml,Files.readAllBytes(preferencesXml(CompetitiveSessionStore.name(1))));
        assertTrue(receipts(1).isEmpty());
        log("R01-identical",new JSONObject().put("retirementIds",new JSONArray(history.keySet()))
                .put("sameRows",true).put("independentlyRetiredRows",4).put("otherConventionUnchanged",true));
    }

    @Test public void malformedRetirementIsReportedAndPreservedWhileValidHistoryStaysVisible() throws Exception {
        installLegacy(0,false);
        try(ActivityController<TableActivity> screen=table(0)){confirm(screen.get(),true);}
        Map<String,String> valid=receipts(0);
        String key=valid.keySet().iterator().next();
        // Keep one well-formed record and put malformed data in a different slot.
        String badKey=CompetitiveSessionStore.RETIRED_PREFIX+"00000000-0000-0000-0000-000000000124";
        JSONObject malformed=new JSONObject(valid.get(key));
        malformed.remove("sha256");
        malformed.put("id","00000000-0000-0000-0000-000000000124");
        malformed.getJSONArray("rows").getJSONObject(0).put("id","f:1");
        malformed.put("sha256",PairedExperimentArchive.hash(malformed.toString()));
        assertTrue(session(0).edit().putString(badKey,malformed.toString()).commit());
        assertTrue(prefs(LabStats.ROUNDS).edit().putString("malformed","{").commit());
        Map<String,String> before=receipts(0);
        for(int i=0;i<2;i++) {
            JSONObject stats=StatisticsSnapshot.read(app());
            assertEquals(2,stats.getLong("unidentifiedRetiredLedgerRows"));
            assertEquals(1,stats.getInt("unreadableRetiredLedgers"));
            assertEquals(1,stats.getInt("unreadableIndexRows"));
        }
        try(ActivityController<TableActivity> screen=table(0)){assertTrue(screen.get().sessionReady);}
        assertEquals(before,receipts(0));
        log("R01-malformed",new JSONObject().put("validRows",2).put("unreadableRetirements",1)
                .put("malformedBytesRetained",true));
    }

    @Test public void losingActiveSnapshotAfterReopenDoesNotLookLikeACommittedClose() throws Exception {
        installLegacy(0,false);
        try(ActivityController<TableActivity> screen=table(0)){confirm(screen.get(),true);}
        try(ActivityController<TableActivity> screen=table(0)){
            assertTrue(screen.get().sessionReady);
            assertNotNull(raw(0));
        }
        Map<String,String> history=receipts(0);
        assertTrue(session(0).edit().remove(CompetitiveSessionStore.STATE).commit());
        try(ActivityController<TableActivity> screen=table(0)){
            assertFalse(screen.get().sessionReady);
            assertNull(screen.get().model);
            assertNull(raw(0));
        }
        assertEquals(history,receipts(0));
        JSONObject stats=StatisticsSnapshot.read(app());
        assertEquals(1,stats.getInt("unreadableLedgers"));
        assertEquals(2,stats.getLong("unidentifiedRetiredLedgerRows"));
    }

    private static JSONObject row(String id,String category) throws Exception {
        return new JSONObject().put("number",1).put("contract","6 ♠").put("id",id)
            .put("profile",0).put("bid",0).put("declarer",0)
            .put("tricks",new JSONArray(new int[]{6,2,2})).put("unplayed",false).put("whistMask",6)
            .put("category",category).put("settlement",new JSONObject()
                .put("pool",new JSONArray("[2,0,0]")).put("mountain",new JSONArray("[0,0,0]"))
                .put("whists",new JSONArray("[[0,0,0],[4,0,0],[4,0,0]]")));
    }

    @Test public void conflictingFreshDuplicatesRejectUnrelatedWritesInBothOrders() throws Exception {
        JSONObject a=row("e:1","manual"), b=row("e:1","auto"), unrelated=row("e:2","assisted");
        assertTrue(LabStats.recordRound(app(),row("c:1","manual")));
        Map<String,?> before=prefs(LabStats.ROUNDS).getAll();
        byte[] beforeXml=Files.readAllBytes(preferencesXml(LabStats.ROUNDS));
        for(JSONArray batch:new JSONArray[]{new JSONArray().put(a).put(unrelated).put(b),
                                          new JSONArray().put(b).put(unrelated).put(a)}) {
            assertFalse(LabStats.recordRounds(app(),batch));
            assertEquals(before,prefs(LabStats.ROUNDS).getAll());
            assertArrayEquals(beforeXml,Files.readAllBytes(preferencesXml(LabStats.ROUNDS)));
        }
        assertTrue(LabStats.recordRounds(app(),new JSONArray().put(a).put(unrelated).put(a)));
        assertEquals(a.toString(),prefs(LabStats.ROUNDS).getString("0:e:1",null));
        assertEquals(unrelated.toString(),prefs(LabStats.ROUNDS).getString("0:e:2",null));
        log("R02-orders",new JSONObject().put("conflictingOrdersRejected",2)
                .put("noPartialIndexWrites",true).put("identicalDuplicateAndUnrelatedAccepted",true));
    }

    @Test public void lostCommitAcknowledgementRestoresPreviouslyDurableValues() throws Exception {
        SharedPreferences store=session(0);
        assertTrue(store.edit().putString(CompetitiveSessionStore.STATE,"previous").commit());
        Map<String,?> before=store.getAll();
        AtomicInteger commits=new AtomicInteger();
        AtomicBoolean persistedBeforeLostAcknowledgement=new AtomicBoolean();
        SharedPreferences ambiguous=(SharedPreferences)Proxy.newProxyInstance(getClass().getClassLoader(),
            new Class<?>[]{SharedPreferences.class},(ignored,method,args)->{
                if(!method.getName().equals("edit"))return method.invoke(store,args);
                SharedPreferences.Editor actual=store.edit();
                return Proxy.newProxyInstance(getClass().getClassLoader(),new Class<?>[]{SharedPreferences.Editor.class},
                    (proxy,edit,parameters)->{
                        Object result=edit.invoke(actual,parameters);
                        if(edit.getName().equals("commit")&&commits.getAndIncrement()==0){
                            assertEquals(true,result);
                            persistedBeforeLostAcknowledgement.set(Files.readString(preferencesXml(CompetitiveSessionStore.name(0)))
                                    .contains("unacknowledged"));
                            return false;
                        }
                        return result==actual?proxy:result;
                    });
            });
        Map<String,String> next=new LinkedHashMap<>();
        next.put(CompetitiveSessionStore.STATE,"unacknowledged");
        next.put(CompetitiveSessionStore.LIFECYCLE,"active");
        synchronized(LabStats.class) {assertFalse(LabStats.publishStrings(ambiguous,before,next));}
        assertTrue(persistedBeforeLostAcknowledgement.get());
        assertEquals(2,commits.get());
        assertEquals(before,store.getAll());
        assertFalse(Files.readString(preferencesXml(CompetitiveSessionStore.name(0))).contains("unacknowledged"));
        log("R01-unconfirmed",new JSONObject().put("firstWriteDurable",true).put("acknowledgementLost",true)
                .put("oldValuesRestoredInCacheAndOnDisk",true));
    }
}
