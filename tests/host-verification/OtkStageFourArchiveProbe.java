package org.preferanslab;

import static org.junit.Assert.*;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

/** OTK-owned fault-injection probes. Mutated digests simulate logically inconsistent
 * but correctly sealed writer output, not an adversarial authentication guarantee. */
@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class OtkStageFourArchiveProbe {
    private static Path root() throws IOException {
        return Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"otk-siv-");
    }
    private static AutomaticExperimentArchive store(Path p) {
        return new AutomaticExperimentArchive(p.toFile(),AutomaticExperimentArchive.MAX_BYTES);
    }
    private static AutomaticExperiment.Config config() {
        return new AutomaticExperiment.Config(2,1,1,4,false,16417L,496913L,PairedExperiment.VOTE);
    }
    private static AutomaticExperiment.Control control() {
        return new AutomaticExperiment.Control(()->{
            var s=new DeviceResources.Snapshot();
            s.status=0; s.headroom=Float.NaN; return s;
        });
    }
    private static JSONObject play(AutomaticExperiment.Config c,AutomaticExperiment.Control ctrl) throws JSONException {
        return new JSONObject(AutomaticExperiment.executeDeal(c.count,0,c.cards,c.budget,c.dealSeed,c.analysisSeed,
                c.trump,c.misere,c.policy,ctrl,20000L));
    }
    private static void seal(Path p,JSONObject d) throws Exception {
        d.remove("sha256");
        d.put("sha256",PairedExperimentArchive.hash(d.toString()));
        Files.writeString(p,d.toString());
    }
    @FunctionalInterface interface Operation {void perform() throws Exception;}
    private static void reject(Operation op,String message) throws Exception {
        try {op.perform();}
        catch(IOException|JSONException|IllegalArgumentException expected){return;}
        fail(message);
    }

    @Test public void impossiblePartialTrickCountRejectedBeforePublication() throws Exception {
        Path dir=root(); var a=store(dir); var r=a.create(config());
        var before=a.begin(r,r.progress,0,0,"otk");
        var ctrl=control();ctrl.pause();
        JSONObject partial=play(r.config,ctrl);
        assertEquals("paused",partial.getString("status"));
        assertEquals(0,partial.getJSONArray("path").length());
        assertEquals(0,partial.getInt("tricks"));
        partial.put("tricks",1);
        Path record=dir.resolve(r.id).resolve("partial-1.json");
        Path checkpoint=dir.resolve(r.id).resolve("checkpoint.json");
        byte[] baseline=Files.readAllBytes(checkpoint);
        reject(()->a.publish(r,before,partial,false,0,0,0,0,"otk"),
                "Published one declarer trick before any card was played");
        assertFalse(Files.exists(record));
        assertArrayEquals(baseline,Files.readAllBytes(checkpoint));
    }

    @Test public void logicallyFalseCommittedOutcomeRejectedOnRecovery() throws Exception {
        Path dir=root(); var a=store(dir); var r=a.create(config());
        var before=a.begin(r,r.progress,0,0,"otk");
        a.publish(r,before,play(r.config,control()),true,0,0,0,0,"otk");
        assertEquals(1,store(dir).recover(r.id).progress.complete);
        Path journal=dir.resolve(r.id),record=journal.resolve("deal-0.json"),checkpoint=journal.resolve("checkpoint.json");
        JSONObject d=new JSONObject(Files.readString(record));
        JSONObject outcome=d.getJSONObject("outcome");
        outcome.put("tricks",1-outcome.getInt("tricks"));
        seal(record,d);
        byte[] evidence=Files.readAllBytes(record),baseline=Files.readAllBytes(checkpoint);
        reject(()->store(dir).recover(r.id),"Recovery accepted terminal trick count contradicting saved play");
        assertArrayEquals(evidence,Files.readAllBytes(record));
        assertArrayEquals(baseline,Files.readAllBytes(checkpoint));
    }

    @Test public void orphanPublishedPartialOutsideCheckpointRejected() throws Exception {
        Path dir=root(); var a=store(dir); var r=a.create(config());
        var before=a.begin(r,r.progress,0,0,"otk");
        var ctrl=control();ctrl.pause();
        a.publish(r,before,play(r.config,ctrl),false,0,0,0,0,"otk");
        assertEquals(1,store(dir).recover(r.id).progress.attempts);
        Path journal=dir.resolve(r.id),orphan=journal.resolve("partial-2.json"),checkpoint=journal.resolve("checkpoint.json");
        JSONObject d=new JSONObject(Files.readString(journal.resolve("partial-1.json")));
        d.put("attempt",2); seal(orphan,d);
        byte[] evidence=Files.readAllBytes(orphan),baseline=Files.readAllBytes(checkpoint);
        reject(()->store(dir).recover(r.id),"Recovery ignored an out-of-range committed attempt");
        assertArrayEquals(evidence,Files.readAllBytes(orphan));
        assertArrayEquals(baseline,Files.readAllBytes(checkpoint));
    }

    @Test public void checkpointCannotRollBackRecordedResourceTime() throws Exception {
        Path dir=root(); var a=store(dir); var r=a.create(config());
        var before=a.begin(r,r.progress,3000,200,"otk");
        a.publish(r,before,play(r.config,control()),true,1000,100,4000,300,"otk");
        assertEquals(4000,store(dir).recover(r.id).progress.elapsed);
        Path journal=dir.resolve(r.id),checkpoint=journal.resolve("checkpoint.json"),record=journal.resolve("deal-0.json");
        JSONObject d=new JSONObject(Files.readString(checkpoint));
        d.put("elapsedMs",0).put("cpuMs",0);seal(checkpoint,d);
        byte[] evidence=Files.readAllBytes(checkpoint),original=Files.readAllBytes(record);
        reject(()->store(dir).recover(r.id),"Recovery accepted a time budget below the committed cumulative resource counters");
        assertArrayEquals(evidence,Files.readAllBytes(checkpoint));
        assertArrayEquals(original,Files.readAllBytes(record));
    }

    @Test public void publicationCannotRollBackReservedResourceTime() throws Exception {
        Path dir=root(); var a=store(dir); var r=a.create(config());
        var before=a.begin(r,r.progress,3000,200,"otk");
        Path journal=dir.resolve(r.id),checkpoint=journal.resolve("checkpoint.json");
        byte[] baseline=Files.readAllBytes(checkpoint);
        JSONObject outcome=play(r.config,control());
        reject(()->a.publish(r,before,outcome,true,0,0,0,0,"otk"),
                "Publication accepted decreasing cumulative resource counters");
        assertFalse(Files.exists(journal.resolve("deal-0.json")));
        assertArrayEquals(baseline,Files.readAllBytes(checkpoint));
    }
}
