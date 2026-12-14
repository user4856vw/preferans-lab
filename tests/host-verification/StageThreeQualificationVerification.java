package org.preferanslab;

import static org.junit.Assert.*;

import android.content.Context;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicBoolean;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageThreeQualificationVerification {
    private static Context app() { return RuntimeEnvironment.getApplication(); }

    private static PairedExperiment.Config settings(int size) {
        return new PairedExperiment.Config(size,7,4,6,4,true,PairedExperiment.UNIFORM,
            PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.MEAN);
    }

    private static List<String> play(PairedExperiment.Config c) {
        List<String> records=new ArrayList<>();
        int exit=PairedExperiment.execute(c.deals,c.budget,c.cards,c.seed,c.trump,c.misere,c.sampling,
            c.a,c.b,c.opponents,new AtomicBoolean(),20000,records::add);
        assertEquals(0,exit);
        assertEquals(c.deals,records.size());
        return records;
    }

    private static File folder(String id) { return new File(app().getFilesDir(),"paired-experiments-v1/"+id); }

    private static JSONObject outcome(int ordinal,int... delta) throws JSONException {
        JSONArray pairs=new JSONArray();
        for (int i=0;i<3;i++) pairs.put(new JSONObject().put("tested",i).put("delta",delta[i]).put("firstDivergence",-1));
        return new JSONObject().put("index",ordinal).put("seats",pairs);
    }

    @Test public void rejectsPublicationOfIncompleteArmsEvenWhenTotalsArePlausible() throws Exception {
        var archive=new PairedExperimentArchive(app());
        String id=archive.createId();
        archive.create(id,settings(1),new PairedExperiment.Tally());
        try {
            archive.append(id,0,outcome(0,0,0,0).toString(),0);
            fail("Partial deal reached publication");
        } catch (IOException expected) {
            assertFalse(new File(folder(id),"deal-0.json").exists());
            assertEquals(0,archive.manifest(id).getJSONObject("summary").getInt("completed"));
        }
    }

    @Test public void missingFinalizedRawDealCannotLeaveASuccessfulSummary() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var settings=settings(2);
        String id=archive.createId();
        var tally=new PairedExperiment.Tally();
        JSONObject header=archive.create(id,settings,tally);
        var records=play(settings);
        for (int i=0;i<2;i++) {
            archive.append(id,i,records.get(i),0);
            tally.add(new JSONObject(records.get(i)),settings.cards);
        }
        archive.checkpoint(id,header.put("summary",tally.document()).put("state","complete").put("censored",0));
        File lost=new File(folder(id),"deal-0.json");
        assertTrue(lost.delete());
        assertTrue(new File(folder(id),"deal-1.json").isFile());
        try {
            JSONObject summary=archive.manifest(id);
            fail("Missing raw deal reported as "+summary.getString("state"));
        } catch (IOException | JSONException expected) {
            assertTrue(new File(folder(id),"deal-1.json").isFile());
        }
    }

    @Test public void validRawCapsuleRecoversWhenManifestWasLost() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var settings=settings(2);
        String id=archive.createId();
        archive.create(id,settings,new PairedExperiment.Tally());
        var records=play(settings);
        archive.append(id,0,records.get(0),0);
        assertTrue(new File(folder(id),"manifest.json").delete());
        assertTrue(new File(folder(id),"deal-0.json").isFile());
        assertTrue(archive.runs().contains(id));
        JSONObject recovered=archive.manifest(id);
        assertEquals("interrupted",recovered.getString("state"));
        assertEquals(1,recovered.getJSONObject("summary").getInt("completed"));
        assertEquals(recovered.toString(),archive.manifest(id).toString());
    }

    @Test public void smallSampleIntervalUsesIndependentDealClusters() throws Exception {
        var tally=new PairedExperiment.Tally();
        assertTrue(tally.document().isNull("meanSignedDelta"));
        tally.add(outcome(0,2,2,2),4);
        assertTrue(tally.document().isNull("clusterSE"));
        tally.add(outcome(1,-2,-2,-2),4);
        JSONObject summary=tally.document();
        assertEquals(0,summary.getDouble("meanSignedDelta"),1e-12);
        assertEquals(2,summary.getDouble("clusterSE"),1e-12);
        assertEquals(3,summary.getInt("wins"));
        assertEquals(3,summary.getInt("losses"));
        assertEquals(-25.4124094723494,summary.getDouble("interval95Low"),1e-8);
        assertEquals(25.4124094723494,summary.getDouble("interval95High"),1e-8);
    }

    @Test public void retainedManifestAndAtomicTemporaryFileRecoverCommittedDealOnlyOnce() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var settings=settings(2);
        String id=archive.createId();
        archive.create(id,settings,new PairedExperiment.Tally());
        var records=play(settings);
        archive.append(id,0,records.get(0),0);
        File temp=new File(folder(id),"deal-1.json.new");
        Files.writeString(temp.toPath(),"{truncated");
        assertTrue(temp.isFile());
        JSONObject recovered=archive.manifest(id);
        assertEquals(1,recovered.getJSONObject("summary").getInt("completed"));
        assertEquals(recovered.toString(),archive.manifest(id).toString());
        assertFalse(new File(folder(id),"deal-1.json").exists());
        assertEquals(0,archive.imported().size());
    }

    @Test public void actualTrackedJniSeparatesSeedDomainsAndPairsTheArms() throws Exception {
        var settings=settings(2);
        for (String sampler:List.of(PairedExperiment.LEGACY,PairedExperiment.UNIFORM)) {
            List<String> stored=new ArrayList<>();
            for (long dealSeed:new long[]{6,211,6}) {
                List<Integer> attempts=new ArrayList<>();
                int exit=PairedExperiment.executeTracked(settings.deals,settings.budget,settings.cards,dealSeed,
                    settings.trump,settings.misere,sampler,settings.a,settings.b,settings.opponents,new AtomicBoolean(),20000,
                    new PairedExperiment.Sink() {
                        @Override public void started(int index) {attempts.add(index);}
                        @Override public void accept(String row) {stored.add(row);}
                    },true,7146283647L);
                assertEquals(0,exit);
                assertEquals(List.of(0,1),attempts);
            }
            for (int deal=0;deal<2;deal++) {
                assertEquals(stored.get(deal),stored.get(deal+4));
                JSONObject a=new JSONObject(stored.get(deal)), b=new JSONObject(stored.get(deal+2));
                assertNotEquals(a.getJSONArray("hands").toString(),b.getJSONArray("hands").toString());
                for (int seat=0;seat<3;seat++) {
                    JSONObject x=a.getJSONArray("seats").getJSONObject(seat), y=b.getJSONArray("seats").getJSONObject(seat);
                    assertEquals(x.getString("stream"),y.getString("stream"));
                    JSONArray ax=x.getJSONObject("a").getJSONArray("decisions"), bx=x.getJSONObject("b").getJSONArray("decisions");
                    for (int i=0;i<ax.length();i++)
                        assertEquals(ax.getJSONObject(i).getString("analysisSeed"),bx.getJSONObject(i).getString("analysisSeed"));
                }
            }
        }
    }

    @Test public void cancellationRecordsStartedWithoutPublishingPartialDeal() throws Exception {
        var cfg=settings(3);
        List<Integer> attempts=new ArrayList<>();
        AtomicBoolean request=new AtomicBoolean();
        int exit=PairedExperiment.executeTracked(cfg.deals,cfg.budget,cfg.cards,cfg.seed,cfg.trump,cfg.misere,cfg.sampling,
            cfg.a,cfg.b,cfg.opponents,request,20000,new PairedExperiment.Sink() {
                @Override public void started(int index) {attempts.add(index);request.set(true);}
                @Override public void accept(String row) {fail("cancelled deal was published");}
            },true,7139L);
        assertEquals(1,exit);
        assertEquals(List.of(0),attempts);
    }

    @Test public void recoversActualTrackedArchiveAndReconstructsTheCountsAndStatistics() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var settings=settings(6);
        String id=archive.createId();
        var tally=new PairedExperiment.Tally();
        JSONObject header=archive.create(id,settings,tally);
        var records=play(settings);
        for (int i=0;i<5;i++) archive.append(id,i,records.get(i),0);
        archive.checkpoint(id,header.put("started",6).put("notStarted",0).put("requested",6));
        JSONObject restored=archive.manifest(id), summary=restored.getJSONObject("summary");
        assertEquals("interrupted",restored.getString("state"));
        assertEquals(6,restored.getInt("started"));
        assertEquals(5,summary.getInt("completed"));
        assertEquals(1,restored.getInt("censored"));
        assertEquals(0,restored.getInt("failed"));
        assertEquals(0,restored.getInt("notStarted"));
        assertEquals(restored.toString(),archive.manifest(id).toString());
        String output=System.getenv("ATOMIC_EVIDENCE_DIR");
        if (output!=null) {
            var raw=new JSONArray();
            for (int i=0;i<5;i++) raw.put(new JSONObject(records.get(i)));
            Files.writeString(new File(output,"qualification-aggregation.json").toPath(),
                new JSONObject().put("manifest",restored).put("raw",raw).toString()+"\n");
            Files.writeString(new File(output,"qualification-summary.csv").toPath(),PairedExperimentsActivity.csv(restored));
        }
    }

    @Test public void formatQuotaAndTargetFailureCannotPublishOrDuplicateDeals() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var config=settings(1);
        String id=archive.createId();
        archive.create(id,config,new PairedExperiment.Tally());
        String row=play(config).get(0);
        assertThrows(IOException.class,()->archive.append(id,0,"{invalid",0));
        assertThrows(IOException.class,()->archive.append(id,0,row,PairedExperimentArchive.ARCHIVE_BUDGET));
        File temp=new File(folder(id),"deal-0.json.new");
        assertTrue(temp.mkdir()); // A directory cannot be opened as the atomic staging file.
        assertThrows(IOException.class,()->archive.append(id,0,row,0));
        assertFalse(new File(folder(id),"deal-0.json").exists());
        assertTrue(temp.delete());
        var pool=java.util.concurrent.Executors.newFixedThreadPool(2);
        try {
            var work=List.<java.util.concurrent.Callable<Boolean>>of(()->tryCommit(archive,id,row),()->tryCommit(archive,id,row));
            var results=pool.invokeAll(work,30,java.util.concurrent.TimeUnit.SECONDS);
            assertNotEquals(results.get(0).get(),results.get(1).get());
        } finally {pool.shutdownNow();}
        var restored=archive.manifest(id);
        assertEquals(1,restored.getJSONObject("summary").getInt("completed"));
        assertEquals(restored.toString(),archive.manifest(id).toString());
        assertThrows(IOException.class,()->archive.append(id,0,row,0));
    }

    @Test public void actualPermissionFailureLeavesPreviousCheckpointAndNoPublishedDeal() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var settings=settings(1);
        String id=archive.createId();
        archive.create(id,settings,new PairedExperiment.Tally());
        byte[] before=Files.readAllBytes(new File(folder(id),"manifest.json").toPath());
        var path=folder(id).toPath();
        var permissions=Files.getPosixFilePermissions(path);
        String raw=play(settings).get(0);
        try {
            Files.setPosixFilePermissions(path,java.nio.file.attribute.PosixFilePermissions.fromString("r-x------"));
            assertFalse("host must exercise an actually unwritable directory",Files.isWritable(path));
            assertThrows(IOException.class,()->archive.append(id,0,raw,0));
            assertFalse(new File(folder(id),"deal-0.json").exists());
            assertArrayEquals(before,Files.readAllBytes(new File(folder(id),"manifest.json").toPath()));
        } finally {Files.setPosixFilePermissions(path,permissions);}
        archive.append(id,0,raw,0);
        assertEquals(1,archive.manifest(id).getJSONObject("summary").getInt("completed"));
    }

    private static boolean tryCommit(PairedExperimentArchive archive,String id,String row) {
        try {
            archive.append(id,0,row,0);
            return true;
        } catch (IOException duplicate) {
            return false;
        }
    }

    @Test public void recoveryRejectsTruncationConfigurationConflictAndUnsupportedHeader() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var config=settings(1);
        String id=archive.createId();
        JSONObject header=archive.create(id,config,new PairedExperiment.Tally());
        archive.append(id,0,play(config).get(0),0);
        File deal=new File(folder(id),"deal-0.json");
        byte[] intact=Files.readAllBytes(deal.toPath());
        byte[] damaged="{".getBytes(java.nio.charset.StandardCharsets.UTF_8);
        Files.write(deal.toPath(),damaged);
        assertThrows(java.io.EOFException.class,()->archive.manifest(id));
        assertArrayEquals(damaged,Files.readAllBytes(deal.toPath()));
        Files.write(deal.toPath(),intact);
        JSONObject altered=new JSONObject(header.toString()).put("schema","org.preferanslab.paired-run/500");
        archive.checkpoint(id,altered);
        assertThrows(JSONException.class,()->archive.manifest(id));
        altered=new JSONObject(header.toString());
        altered.getJSONObject("config").put("seed","444");
        archive.checkpoint(id,altered);
        assertThrows(JSONException.class,()->archive.manifest(id));
        assertArrayEquals(intact,Files.readAllBytes(deal.toPath()));
        archive.checkpoint(id,header);
        assertEquals(1,archive.manifest(id).getJSONObject("summary").getInt("completed"));
    }

    @Test public void rejectedAndRepeatedImportsLeaveOtherUserDataAndStatisticsUntouched() throws Exception {
        var archive=new PairedExperimentArchive(app());
        var config=settings(1);
        String id=archive.createId();
        archive.create(id,config,new PairedExperiment.Tally());
        archive.append(id,0,play(config).get(0),0);
        JSONObject original=archive.manifest(id), document=archive.deal(id,0);
        var competitive=app().getSharedPreferences(TableActivity.SESSION,0);
        assertTrue(competitive.edit().putString("state","competitive sentinel").commit());
        File unrelated=new File(app().getFilesDir(),"training-draft-sentinel");
        Files.writeString(unrelated.toPath(),"training sentinel");
        JSONObject substituted=new JSONObject(document.toString());
        substituted.getJSONObject("deal").put("index",2);
        assertThrows(JSONException.class,()->archive.importDeal(substituted));
        assertEquals(0,archive.imported().size());
        var replay=archive.importDeal(document);
        assertEquals(replay.digest,archive.importDeal(document).digest);
        assertEquals(1,archive.imported().size());
        assertTrue(replay.training(0,false).hindsight);
        assertTrue(replay.training(0,true).hindsight);
        assertEquals(original.toString(),archive.manifest(id).toString());
        assertEquals("competitive sentinel",competitive.getString("state",""));
        assertEquals("training sentinel",Files.readString(unrelated.toPath()));
    }


    @Test public void actualLargeFontScreenRunsAAAndReportsProtocolAndOutcomeCounts() throws Exception {
        RuntimeEnvironment.setQualifiers("+w640dp-h380dp-land");
        try (var screen=org.robolectric.Robolectric.buildActivity(PairedExperimentsActivity.class).setup()) {
            var activity=screen.get();
            var config=new android.content.res.Configuration(activity.getResources().getConfiguration());
            config.fontScale=1.6f;
            screen.configurationChange(config);
            activity=screen.get();
            assertEquals(1.6f,activity.getResources().getConfiguration().fontScale,0.01f);
            var view=activity.getWindow().getDecorView();
            var labels=new java.util.HashMap<String,android.view.View>();
            index(view,labels);
            ((android.widget.Spinner)labels.get("Алгоритм B · Кандидат")).setSelection(0);
            ((android.widget.Spinner)labels.get("Алгоритм соперников")).setSelection(1);
            ((android.widget.EditText)labels.get("Независимые раздачи · 1–10 000")).setText("2");
            ((android.widget.EditText)labels.get("Зерно анализа · пусто для независимой генерации")).setText("586");
            assertTrue(labels.get("Запустить эксперимент").performClick());
            PairedExperiment.Run active=PairedExperiment.current();
            assertNotNull(active);
            long stop=System.nanoTime()+java.util.concurrent.TimeUnit.SECONDS.toNanos(20);
            while (active.running && System.nanoTime()<stop) Thread.sleep(25);
            assertFalse(active.running);
            org.robolectric.Shadows.shadowOf(android.os.Looper.getMainLooper()).idleFor(250,java.util.concurrent.TimeUnit.MILLISECONDS);
            var summary=active.snapshot;
            assertEquals("complete",summary.getString("state"));
            assertEquals(2,summary.getInt("requested"));
            assertEquals(2,summary.getInt("started"));
            assertEquals(0,summary.getInt("notStarted"));
            assertEquals(0,summary.getInt("censored"));
            assertEquals(6,summary.getJSONObject("summary").getInt("ties"));
            assertEquals(0,summary.getJSONObject("summary").getDouble("meanSignedDelta"),0);
            assertEquals(0,summary.getJSONObject("summary").getDouble("interval95High"),0);
            assertEquals("586",summary.getJSONObject("config").getString("analysisRoot"));
            labels.clear();
            index(view,labels);
            assertTrue(labels.keySet().stream().anyMatch(x->x.startsWith("Контроль A/A") || x.contains("Контроль A/A")));
            assertTrue(labels.keySet().stream().anyMatch(x->x.contains("Запрошено 2, начато 2, не начато 0")));
            assertTrue(labels.keySet().stream().anyMatch(x->x.contains("95% интервал Стьюдента")));
            String[] csv=PairedExperimentsActivity.csv(summary).split("\n");
            String[] keys=csv[0].split(","), fields=csv[1].split(",",-1);
            assertEquals(keys.length,fields.length);
            for (int i=0;i<keys.length;i++) if (keys[i].equals("analysis_root")) assertEquals("586",fields[i]);
            String dir=System.getenv("ATOMIC_EVIDENCE_DIR");
            if (dir!=null) {
                int w=640,h=380;
                view.measure(android.view.View.MeasureSpec.makeMeasureSpec(w,android.view.View.MeasureSpec.EXACTLY),
                    android.view.View.MeasureSpec.makeMeasureSpec(h,android.view.View.MeasureSpec.EXACTLY));
                view.layout(0,0,w,h);
                // The content root may wrap the scroll view depending on the host theme.
                android.widget.ScrollView body=findScroll(view);
                assertNotNull(body);
                body.scrollTo(0,Math.max(0,body.getChildAt(0).getHeight()-h));
                var bitmap=android.graphics.Bitmap.createBitmap(w,h,android.graphics.Bitmap.Config.ARGB_8888);
                view.draw(new android.graphics.Canvas(bitmap));
                try (var out=new java.io.FileOutputStream(new File(dir,"qualification-large-font.png"))) {
                    assertTrue(bitmap.compress(android.graphics.Bitmap.CompressFormat.PNG,100,out));
                }
            }
        }
    }

    private static android.widget.ScrollView findScroll(android.view.View view) {
        if (view instanceof android.widget.ScrollView) return (android.widget.ScrollView)view;
        if (view instanceof android.view.ViewGroup) {
            var parent=(android.view.ViewGroup)view;
            for (int i=0;i<parent.getChildCount();i++) {
                var scroll=findScroll(parent.getChildAt(i));
                if (scroll!=null) return scroll;
            }
        }
        return null;
    }

    private static void index(android.view.View view,java.util.Map<String,android.view.View> labels) {
        if (view.getContentDescription()!=null) labels.putIfAbsent(view.getContentDescription().toString(),view);
        if (view instanceof android.widget.TextView) {
            var label=((android.widget.TextView)view).getText();
            if (label!=null) labels.putIfAbsent(label.toString(),view);
        }
        if (view instanceof android.view.ViewGroup) {
            var group=(android.view.ViewGroup)view;
            for (int i=0;i<group.getChildCount();i++) index(group.getChildAt(i),labels);
        }
    }


    @Test public void aggregatedFixturesCoverSmallDependentAndZeroVarianceSamples() throws Exception {
        int[][] mixed={{3,0,0},{-2,-2,-2},{3,3,3}};
        int[][] dependent={{2,2,2},{-2,-2,-2}};
        int[][] zeroVariance={{1,1,1},{0,1,2},{3,0,0}};
        int[][][] fixtures={ {}, {{1,-3,1}}, dependent, mixed, zeroVariance, {{0,0,0},{0,0,0}} };
        JSONArray reports=new JSONArray();
        for (int[][] rows:fixtures) {
            var tally=new PairedExperiment.Tally();
            JSONArray inputs=new JSONArray();
            for (int i=0;i<rows.length;i++) {
                tally.add(outcome(i,rows[i]),4);
                inputs.put(new JSONArray(rows[i]));
            }
            JSONObject report=tally.document();
            assertEquals(rows.length,report.getInt("completed"));
            reports.put(new JSONObject().put("rawSeatDeltas",inputs).put("summary",report));
        }
        String output=System.getenv("ATOMIC_EVIDENCE_DIR");
        if (output!=null) Files.writeString(new File(output,"qualification-statistics-fixtures.json").toPath(),reports.toString()+"\n");
    }

}
