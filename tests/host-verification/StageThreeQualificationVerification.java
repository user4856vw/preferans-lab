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
}
