package org.preferanslab;

import static org.junit.Assert.*;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HexFormat;
import java.util.Locale;
import java.util.Map;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageTenDataVerification {
    private static Context app(){return RuntimeEnvironment.getApplication();}
    private static SharedPreferences prefs(String name){return app().getSharedPreferences(name,0);}
    private static String digest(String document) throws Exception {
        return HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(ExperimentReports.utf8(document)));
    }
    private static void evidence(String name,String value) throws Exception {
        String directory=System.getenv("ATOMIC_EVIDENCE_DIR");
        if(directory==null)directory=System.getenv("PREFERANS_WP10_EVIDENCE");
        if(directory!=null)Files.writeString(Path.of(directory).resolve("wp10-"+name),value);
    }
    private static long settled(JSONObject snapshot,String category) throws Exception {
        JSONArray groups=snapshot.getJSONArray("competitive");
        for(int i=0;i<groups.length();i++) {
            JSONObject group=groups.getJSONObject(i);
            if(group.getString("category").equals(category))return group.getLong("settled");
        }
        return 0;
    }
    private static JSONObject settledRound(String id,String category,int number) throws Exception {
        return new JSONObject().put("number",number).put("contract","6 ♠")
            .put("id",id).put("profile",0).put("bid",0).put("declarer",0)
            .put("tricks",new JSONArray(new int[]{6,2,2})).put("unplayed",false).put("whistMask",6)
            .put("category",category).put("settlement",new JSONObject()
                .put("pool",new JSONArray(new int[]{2,0,0})).put("mountain",new JSONArray(new int[]{0,0,0}))
                .put("whists",new JSONArray("[[0,0,0],[4,0,0],[4,0,0]]")));
    }

    @Test public void mixedCountersAndUnknownLegacyRemainDisjointAcrossRepeatedReads() throws Exception {
        assertTrue(LabStats.recordRounds(app(),new JSONArray().put(settledRound("a:1","manual",1))
                .put(settledRound("a:2","assisted",2)).put(settledRound("a:3","auto",3))));
        JSONObject legacy=settledRound("a:4","manual",4);
        legacy.remove("category");
        assertTrue(prefs(LabStats.ROUNDS).edit().putString("0:a:4",legacy.toString()).putString("bad","{").commit());
        assertTrue(prefs(LabStats.TRAINING).edit().putLong("training/closed/sessions",2).putLong("training/open/moves",8)
                .putLong("table/replay/5/games",1).putLong("table/replay/5/tricks",0)
                .putLong("practice_auction/manual/contract/games",4).putLong("auto/results/5/games",5)
                .putLong("auto/results/5/zero",3).putLong("training/pickup/analyses",0).commit());
        Map<String,?> rounds=prefs(LabStats.ROUNDS).getAll(),practice=prefs(LabStats.TRAINING).getAll();
        JSONObject first=StatisticsSnapshot.read(app());
        for(String category:new String[]{"manual","assisted","auto","unknown"}) assertEquals(1,settled(first,category));
        assertEquals(1,first.getInt("unreadableIndexRows"));
        assertEquals(6,first.getJSONArray("training").length());
        assertEquals(2,first.getJSONObject("research").getJSONArray("legacyCounters").length());
        assertTrue(first.toString().contains("\"visibility\":\"replay\""));
        assertFalse(first.toString().contains("a:1"));
        assertEquals(first.toString(),StatisticsSnapshot.read(app()).toString());
        assertEquals(rounds,prefs(LabStats.ROUNDS).getAll());
        assertEquals(practice,prefs(LabStats.TRAINING).getAll());
        evidence("statistics.json",first.toString(2));
    }

    @Test public void committedLedgerBridgesInterruptedIndexingAndLegacyBytesSurviveReads() throws Exception {
        String raw;
        try(ActivityController<TableActivity> controller=Robolectric.buildActivity(TableActivity.class,
                new Intent(app(),TableActivity.class).putExtra("competitive",true)).setup()) {
            TableActivity t=controller.get();
            t.paused=true;t.awaitingResume=false;t.seed=2026120603L;t.analysis=123;t.leader=0;
            t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));t.load();
            assertEquals(1,t.phase());
            long own=t.model.optLong("own"),one=Long.lowestOneBit(own);
            t.discard=one|Long.lowestOneBit(own&~one);
            t.declared=0;t.defence.addAll(Arrays.asList(0,0));t.load();
            assertTrue(t.done()&&t.model.optBoolean("unplayed"));
            raw=prefs(TableActivity.SESSION).getString("state",null);
            assertNotNull(raw);
        }
        // Lose only the derivative index, as when a process stops after the primary commit.
        assertTrue(prefs(LabStats.ROUNDS).edit().clear().commit());
        assertEquals(0,prefs(LabStats.ROUNDS).getAll().size());
        JSONObject projected=StatisticsSnapshot.read(app());
        assertEquals(1,settled(projected,"manual"));
        assertTrue(projected.getJSONArray("competitive").getJSONObject(0).isNull("meanTricks"));
        assertEquals(raw,prefs(TableActivity.SESSION).getString("state",null));
        JSONArray history=SessionSnapshot.read(raw,0).getJSONArray("rounds");
        assertTrue(LabStats.recordRounds(app(),history));
        assertTrue(LabStats.recordRounds(app(),history));
        assertEquals(1,prefs(LabStats.ROUNDS).getAll().size());
        assertEquals(1,settled(StatisticsSnapshot.read(app()),"manual"));

        JSONObject predecessor=new JSONObject(raw).put("version",1);
        predecessor.remove("opponentPolicyVersion");predecessor.remove("paused");
        JSONObject oldRow=predecessor.getJSONArray("rounds").getJSONObject(0);
        for(String key:new String[]{"id","profile","bid","declarer","tricks","unplayed","whistMask","category"})oldRow.remove(key);
        String old=predecessor.toString();
        assertTrue(prefs(TableActivity.SESSION).edit().putString("state",old).commit());
        JSONObject oldProjection=StatisticsSnapshot.read(app());
        assertEquals(1,oldProjection.getInt("unidentifiedCurrentLedgerRows"));
        assertEquals(1,settled(oldProjection,"manual")); // the indexed copy is counted once
        String after=prefs(TableActivity.SESSION).getString("state",null);
        assertEquals(old,after);
        evidence("legacy-preservation.json",new JSONObject().put("beforeSha256",digest(old)).put("afterSha256",digest(after))
                .put("currentSourceSha256",digest(raw)).put("projected",oldProjection).toString(2));
    }

    @Test public void abortedIndexRepairLeavesEveryPreviouslyCommittedRecordIntact() throws Exception {
        JSONObject established=settledRound("b:1","manual",1);
        assertTrue(LabStats.recordRound(app(),established));
        Map<String,?> before=prefs(LabStats.ROUNDS).getAll();
        JSONArray conflicting=new JSONArray().put(settledRound("b:2","assisted",2))
                .put(settledRound("b:1","auto",1));
        assertFalse(LabStats.recordRounds(app(),conflicting));
        assertEquals(before,prefs(LabStats.ROUNDS).getAll());
        assertTrue(LabStats.recordRounds(app(),new JSONArray().put(settledRound("b:2","assisted",2)).put(established)));
        assertEquals(2,prefs(LabStats.ROUNDS).getAll().size());
    }

    @Test public void verifiedExportUsesExactUtf8AndPreservesCollisionAndInterruptedFiles() throws Exception {
        JSONObject summary=new PairedExperiment.Tally().document();
        JSONObject c=new PairedExperiment.Config(2,1,1,491L,4,false,PairedExperiment.UNIFORM,PairedExperiment.VOTE,
                PairedExperiment.MEAN,PairedExperiment.VOTE).document();
        String error="Ошибка, \"мир\"\r\nNext line";
        JSONObject report=new JSONObject().put("state","failed").put("config",c).put("summary",summary)
                .put("failed",1).put("censored",0).put("message",error).put("requested",2).put("started",1).put("notStarted",1);
        Locale previous=Locale.getDefault();
        String csv;
        try {
            Locale.setDefault(Locale.forLanguageTag("ru-RU"));
            csv=ExperimentReports.pairedCsv(report);
            Locale.setDefault(Locale.US);
            assertEquals(csv,ExperimentReports.pairedCsv(report));
        } finally { Locale.setDefault(previous); }
        assertTrue(csv.contains("\"Ошибка, \"\"мир\"\"\r\nNext line\""));
        assertTrue(csv.contains(ExperimentReports.PAIRED_CSV));
        assertTrue(summary.isNull("clusterSE"));
        byte[] bytes=ExperimentReports.utf8(csv);
        DocumentTree tree=new DocumentTree();
        SharedPreferences journal=prefs("wp10-provider-fixture");
        Uri saved=PortableStorage.publish(tree,journal,"pending","Отчёт, 1",bytes,PortableStorage.Format.CSV);
        assertEquals("Отчёт, 1.csv",tree.name(saved));
        assertArrayEquals(bytes,tree.read(saved));
        assertThrows(PortableStorage.NameConflict.class,()->PortableStorage.publish(tree,journal,"pending",
                "Отчёт, 1.csv",new byte[]{0},PortableStorage.Format.CSV));
        tree.interrupt=true;
        assertThrows(IOException.class,()->PortableStorage.publish(tree,journal,"pending","interrupted",bytes,PortableStorage.Format.CSV));
        assertNull(tree.find("interrupted.csv"));
        assertArrayEquals(bytes,tree.read(saved));
        tree.interrupt=false;
        Uri retried=PortableStorage.publish(tree,journal,"pending","interrupted",bytes,PortableStorage.Format.CSV);
        assertArrayEquals(bytes,tree.read(retried));
        assertEquals(csv,new String(tree.read(retried),java.nio.charset.StandardCharsets.UTF_8));
        evidence("paired-failed.csv",csv);
        evidence("paired-failed.json",report.toString(2));
    }

    @Test public void batchPartialExportsNeverContainUnfinishedHandsOrInventedEvaluationCounts() throws Exception {
        Path root=Files.createTempDirectory(app().getCacheDir().toPath(),"wp10-partial-");
        AutomaticExperimentArchive a=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
        AutomaticExperiment.Config c=new AutomaticExperiment.Config(4,4,8,4,true,16,128,PairedExperiment.VOTE);
        AutomaticExperimentArchive.Run r=a.create(c);
        AutomaticExperimentArchive.Progress running=a.begin(r,r.progress,0,0,"host");
        AutomaticExperiment.Control pause=new AutomaticExperiment.Control(()->new DeviceResources.Snapshot());
        pause.pause();
        JSONObject outcome=new JSONObject(AutomaticExperiment.executeDeal(c.count,0,c.cards,c.budget,c.dealSeed,c.analysisSeed,
                c.trump,c.misere,c.policy,pause,20000L));
        assertTrue(outcome.has("hands")); // Confirm that the real partial record is sensitive.
        assertEquals("paused",outcome.getString("status"));
        a.publish(r,running,outcome,false,1,0,1,0,"host");
        r=a.recover(r.id);
        JSONObject partial=a.attemptReport(r,1);
        assertEquals("paused",partial.getString("state"));
        assertEquals(0,partial.getLong("evaluatedWorlds"));
        assertFalse(partial.toString().matches("(?s).*(hands|path|analysisSeed|decisions).*"));
        a.begin(r,r.progress,3,1,"host");
        r=a.recover(r.id);
        JSONObject interrupted=a.attemptReport(r,2);
        assertEquals("process-interrupted",interrupted.getString("state"));
        assertTrue(interrupted.isNull("evaluatedWorlds"));
        assertTrue(interrupted.getLong("budgetReservationMs")>0);
        assertEquals(0,r.progress.complete);
        JSONObject report=ExperimentReports.automatic(r);
        assertEquals(1,report.getInt("censored"));
        assertEquals(3,report.getInt("notStarted"));
        evidence("batch-attempt.json",partial.toString(2));
        evidence("batch-interrupted.json",interrupted.toString(2));
        evidence("batch-interrupted.csv",ExperimentReports.automaticCsv(report));
    }

    @Test public void openingAndImportingPairedReplayNeverReplacesTheTrainingDraft() throws Exception {
        PairedExperiment.Config c=new PairedExperiment.Config(1,2,2,491L,4,false,PairedExperiment.UNIFORM,
                PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.VOTE);
        PairedExperiment.Run worker=PairedExperiment.start(app(),c);
        long deadline=System.nanoTime()+java.util.concurrent.TimeUnit.SECONDS.toNanos(10);
        while(worker.running&&System.nanoTime()<deadline)Thread.sleep(10);
        assertFalse("Paired worker failed to end",worker.running);
        assertEquals("complete",worker.snapshot.getString("state"));
        JSONObject summary=worker.snapshot.getJSONObject("summary");
        assertTrue(summary.getLong("evaluatedWorlds")>0);
        assertEquals(36,summary.getLong("forcedDecisions")+summary.getLong("strategicDecisions"));
        PairedExperimentArchive archive=new PairedExperimentArchive(app());
        JSONObject record=archive.deal(worker.id,0);
        assertEquals(archive.importDeal(record).digest,archive.importDeal(record).digest);
        assertEquals(1,archive.imported().size());
        var replay=archive.importDeal(record).training(0,false);
        assertTrue(replay.open);
        assertTrue(replay.hindsight);
        assertTrue(TrainingScenario.storage(app()).edit().putString(TrainingScenario.DRAFT,"previous training draft").commit());
        Map<String,?> history=prefs(LabStats.ROUNDS).getAll(),training=prefs(LabStats.TRAINING).getAll();
        try(ActivityController<TableActivity> screen=Robolectric.buildActivity(TableActivity.class,
                new Intent(app(),TableActivity.class).putExtra(TrainingScenario.EXTRA,replay.document().toString())).setup()) {
            assertFalse(screen.get().competitive);
            assertNotNull(screen.get().model);
            JSONObject expected=replay.at(replay.cursor(),0,1,null);
            assertEquals(expected.getJSONArray("hands").toString(),screen.get().model.getJSONArray("hands").toString());
            assertEquals(expected.getJSONArray("tricks").toString(),screen.get().model.getJSONArray("tricks").toString());
            screen.get().saveSession();
        }
        assertEquals("previous training draft",TrainingScenario.storage(app()).getString(TrainingScenario.DRAFT,null));
        assertEquals(history,prefs(LabStats.ROUNDS).getAll());
        assertEquals(training,prefs(LabStats.TRAINING).getAll());
        assertEquals(record.toString(),archive.deal(worker.id,0).toString());
    }

    private static final class DocumentTree implements PortableStorage.DocumentTree {
        final Map<Uri,String> names=new HashMap<>();
        final Map<Uri,byte[]> data=new HashMap<>();
        boolean interrupt;
        public Uri find(String name){return names.entrySet().stream().filter(e->name.equals(e.getValue())).map(Map.Entry::getKey).findFirst().orElse(null);}
        public Uri create(String name){
            Uri id=Uri.parse("content://wp10.fixture/document/"+java.util.UUID.randomUUID());
            names.put(id,name);return id;
        }
        public String name(Uri file){return names.get(file);}
        public void write(Uri file,byte[] content) throws IOException {
            data.put(file,Arrays.copyOf(content,interrupt?content.length/2:content.length));
            if(interrupt)throw new IOException("injected half-write");
        }
        public byte[] read(Uri file){return data.get(file).clone();}
        public Uri rename(Uri file,String name){names.put(file,name);return file;}
        public void delete(Uri file){names.remove(file);data.remove(file);}
    }
}
