package org.preferanslab;
import static org.junit.Assert.*;
import android.content.Context;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.concurrent.atomic.AtomicBoolean;
import org.json.*;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class OtkStageThreeProbe {
    private Context app(){return RuntimeEnvironment.getApplication();}
    private PairedExperiment.Config config(long seed){
        return new PairedExperiment.Config(2,13,4,seed,4,true,PairedExperiment.UNIFORM,
            PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.MEAN,89173625L);
    }
    private List<String> play(PairedExperiment.Config c){
        List<String> rows=new ArrayList<>();
        assertEquals(0,PairedExperiment.executeTracked(c.deals,c.budget,c.cards,c.seed,c.trump,c.misere,
            c.sampling,c.a,c.b,c.opponents,new AtomicBoolean(),20000,rows::add,true,c.analysisRoot));
        assertEquals(2,rows.size()); return rows;
    }
    private Path path(String id,String name){return app().getFilesDir().toPath().resolve("paired-experiments-v1").resolve(id).resolve(name);}
    @Test public void rejectsForeignRunCapsuleEvenWithValidDigest() throws Exception {
        var a=new PairedExperimentArchive(app()); var c=config(519);
        String x=a.createId(),y=a.createId();
        a.create(x,c,new PairedExperiment.Tally()); a.create(y,c,new PairedExperiment.Tally());
        String raw=play(c).get(0);
        a.append(x,0,raw,0); a.append(y,0,raw,0);
        byte[] original=Files.readAllBytes(path(y,"deal-0.json"));
        byte[] foreign=Files.readAllBytes(path(x,"deal-0.json"));
        assertFalse(Arrays.equals(original,foreign));
        Files.write(path(y,"deal-0.json"),foreign);
        try {a.manifest(y); fail("foreign run accepted");}
        catch(IOException | JSONException expected){assertArrayEquals(foreign,Files.readAllBytes(path(y,"deal-0.json")));}
        Files.write(path(y,"deal-0.json"),original);
        assertEquals(1,a.manifest(y).getJSONObject("summary").getInt("completed"));
        assertEquals(1,a.manifest(x).getJSONObject("summary").getInt("completed"));
    }
    @Test public void rejectsAlteredTerminalTrickCountBeforePublication() throws Exception {
        var a=new PairedExperimentArchive(app()); var c=config(718);
        String id=a.createId(); a.create(id,c,new PairedExperiment.Tally());
        JSONObject row=new JSONObject(play(c).get(0));
        JSONObject pair=row.getJSONArray("seats").getJSONObject(0);
        pair.put("delta",pair.getInt("delta")==4?3:pair.getInt("delta")+1);
        try {a.append(id,0,row.toString(),0); fail("inconsistent signed outcome published");}
        catch(IOException expected){assertFalse(Files.exists(path(id,"deal-0.json")));}
        assertEquals(0,a.manifest(id).getJSONObject("summary").getInt("completed"));
    }
    @Test public void clusterVarianceWithNonidenticalSeatDeltas() throws Exception {
        int[][] rows={{4,-1,0},{-3,-3,0},{2,2,2},{0,0,0}};
        var tally=new PairedExperiment.Tally();
        for(int i=0;i<rows.length;i++){
            JSONArray seats=new JSONArray();
            for(int j=0;j<3;j++) seats.put(new JSONObject().put("tested",j).put("delta",rows[i][j]).put("firstDivergence",-1));
            tally.add(new JSONObject().put("index",i).put("seats",seats),4);
        }
        JSONObject s=tally.document();
        // independent arithmetic: cluster means 1,-2,2,0; mean .25; sum squared deviations 8.75.
        assertEquals(.25,s.getDouble("meanSignedDelta"),1e-12);
        assertEquals(Math.sqrt(8.75/12),s.getDouble("clusterSE"),1e-12);
        assertEquals(4,s.getInt("wins")); assertEquals(3,s.getInt("losses")); assertEquals(5,s.getInt("ties"));
        assertEquals(.25-3.18244630528426*Math.sqrt(8.75/12),s.getDouble("interval95Low"),1e-9);
    }
    public static class Pass { @Test public void normal(){assertEquals(6,2*3);} }
    public static class Abort { @Test public void aborted(){Assume.assumeTrue(false); fail("unreachable");} }
    public static class Skip { @Ignore @Test public void ignored(){fail("unreachable");} }
    public static class Mixed { @Test public void normal(){assertTrue(true);} @Test public void aborted(){Assume.assumeTrue(false);} }
}
