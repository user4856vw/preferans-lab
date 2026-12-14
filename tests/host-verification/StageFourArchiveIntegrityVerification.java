package org.preferanslab;

import static org.junit.Assert.*;
import static org.preferanslab.StageFourExperimentVerification.artifact;
import static org.preferanslab.StageFourExperimentVerification.config;
import static org.preferanslab.StageFourExperimentVerification.ordinary;
import static org.preferanslab.StageFourExperimentVerification.play;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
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
public class StageFourArchiveIntegrityVerification {
    private static Path root() throws IOException {
        return Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"automatic-integrity-");
    }

    private static AutomaticExperimentArchive store(Path directory) {
        return new AutomaticExperimentArchive(directory.toFile(),AutomaticExperimentArchive.MAX_BYTES);
    }

    private static void seal(Path file,JSONObject data) throws Exception {
        data.remove("sha256");
        data.put("sha256",PairedExperimentArchive.hash(data.toString()));
        Files.writeString(file,data.toString());
    }

    @FunctionalInterface interface Operation {void perform() throws Exception;}

    private static void rejected(Operation operation) throws Exception {
        try {
            operation.perform();
            fail("Archive accepted a contradictory record");
        } catch(IOException|JSONException|IllegalArgumentException expected) { }
    }

    private static JSONObject prefix(JSONObject line,int count) throws Exception {
        JSONObject out=new JSONObject(line.toString());
        JSONArray path=out.getJSONArray("path"),decisions=out.getJSONArray("decisions");
        JSONArray cards=new JSONArray(),observations=new JSONArray();
        for(int i=0;i<count;i++){
            cards.put(path.getInt(i));
            observations.put(decisions.getJSONObject(i));
        }
        return out.put("path",cards).put("decisions",observations).put("status","paused")
                .put("tricks",decisions.getJSONObject(count).getInt("taken"));
    }

    private static JSONObject paused(AutomaticExperiment.Config config,int index) throws Exception {
        var control=ordinary();
        control.pause();
        return play(config,index,control,20_000);
    }

    @Test public void validatesPartialPrefixAndTrickCountBeforePublicationAndDuringRecovery() throws Exception {
        AutomaticExperiment.Config chosen=null;
        JSONObject genuine=null;
        int illegal=-1,step=-1;
        for(long seed=16417;seed<16433&&genuine==null;seed++) {
            var cfg=new AutomaticExperiment.Config(2,4,7,0,false,seed,496913,PairedExperiment.VOTE);
            JSONObject line=play(cfg,0,ordinary(),20_000);
            JSONArray decisions=line.getJSONArray("decisions");
            for(int i=3;i<decisions.length()-1;i++) {
                JSONObject row=decisions.getJSONObject(i);
                long forbidden=row.getLong("own")&~row.getLong("legal");
                if("forced".equals(row.getString("method"))&&forbidden!=0) {
                    chosen=cfg;
                    genuine=prefix(line,i+1);
                    illegal=Long.numberOfTrailingZeros(forbidden);
                    step=i;
                    break;
                }
            }
        }
        assertNotNull("fixture must exercise a genuine partial trick and a held but illegal card",genuine);
        assertTrue(step>=3);
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(chosen);
        var before=archive.begin(run,run.progress,0,0,"fixture");
        Path journal=dir.resolve(run.id),record=journal.resolve("partial-1.json"),checkpoint=journal.resolve("checkpoint.json");
        byte[] active=Files.readAllBytes(checkpoint);
        JSONObject altered=new JSONObject(genuine.toString());
        altered.getJSONArray("path").put(step,illegal);
        JSONObject end=altered.getJSONArray("decisions").getJSONObject(step);
        end.put("selected",illegal).put("voting",illegal).put("expected",illegal).put("legal",1L<<illegal);
        // A structurally plausible held card that violates follow-suit/trump constraints.
        JSONObject structural=new JSONObject().put("run",run.id).put("identity",run.digest).put("attempt",1).put("index",0)
                .put("wallMs",0).put("cpuMs",0).put("elapsedMs",0).put("runCpuMs",0).put("device","fixture").put("outcome",altered);
        assertEquals(illegal,new AutomaticExperimentArchive.Deal(run,structural,0,false).path[step]);
        rejected(()->archive.publish(run,before,altered,false,0,0,0,0,"fixture"));
        assertFalse(Files.exists(record));
        assertArrayEquals(active,Files.readAllBytes(checkpoint));
        archive.publish(run,before,genuine,false,0,0,0,0,"fixture");
        assertEquals("paused",store(dir).recover(run.id).progress.state);
        byte[] saved=Files.readAllBytes(checkpoint);
        JSONObject resealed=new JSONObject(Files.readString(record));
        resealed.put("outcome",altered);
        seal(record,resealed);
        byte[] evidence=Files.readAllBytes(record);
        rejected(()->store(dir).recover(run.id));
        assertArrayEquals(evidence,Files.readAllBytes(record));
        assertArrayEquals(saved,Files.readAllBytes(checkpoint));
        artifact("siv-r03-partial.json",new JSONObject().put("seed",chosen.dealSeed).put("prefixLength",step+1)
                .put("genuineTricks",genuine.getInt("tricks")).put("heldIllegalCard",illegal)
                .put("structurallyValid",true).put("publicationRejected",true).put("recoveryRejected",true).toString()+"\n");
    }

    @Test public void committedReadDoesNotRepairOrAcceptResealedContradictoryBackup() throws Exception {
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(2,1,1,false));
        var pending=archive.begin(run,run.progress,0,0,"fixture");
        archive.publish(run,pending,play(run.config,0,ordinary(),20_000),true,0,0,0,0,"fixture");
        Path journal=dir.resolve(run.id),record=journal.resolve("deal-0.json"),backup=journal.resolve("deal-0.json.bak");
        byte[] committed=Files.readAllBytes(record),checkpoint=Files.readAllBytes(journal.resolve("checkpoint.json"));
        JSONObject altered=new JSONObject(Files.readString(record));
        JSONObject outcome=altered.getJSONObject("outcome");
        outcome.put("tricks",1-outcome.getInt("tricks"));
        seal(backup,altered);
        byte[] evidence=Files.readAllBytes(backup);
        rejected(()->archive.deal(run,0));
        rejected(()->store(dir).recover(run.id));
        assertArrayEquals(committed,Files.readAllBytes(record));
        assertArrayEquals(evidence,Files.readAllBytes(backup));
        assertArrayEquals(checkpoint,Files.readAllBytes(journal.resolve("checkpoint.json")));
    }

    @Test public void completeAttemptInventoryPreservesBackupsAndDistinguishesUncommittedTemps() throws Exception {
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(2,1,1,false));
        var pending=archive.begin(run,run.progress,0,0,"fixture");
        archive.publish(run,pending,paused(run.config,0),false,0,0,0,0,"fixture");
        Path journal=dir.resolve(run.id),record=journal.resolve("partial-1.json"),backup=journal.resolve("partial-1.json.bak"),
                temp=journal.resolve("partial-2.json.new");
        Files.move(record,backup);
        Files.writeString(temp,"{");
        byte[] committed=Files.readAllBytes(backup),checkpoint=Files.readAllBytes(journal.resolve("checkpoint.json"));
        assertEquals(1,store(dir).recover(run.id).progress.attempts);
        assertFalse(Files.exists(record));
        assertArrayEquals(committed,Files.readAllBytes(backup));
        assertEquals("{",Files.readString(temp));
        // A legacy backup is still authoritative with an unfinished base beside it.
        Files.writeString(record,"{incomplete base");
        assertEquals("paused",store(dir).recover(run.id).progress.state);
        assertEquals("{incomplete base",Files.readString(record));
        Path orphan=journal.resolve("partial-2.json.bak");
        seal(orphan,new JSONObject(Files.readString(backup)).put("attempt",2));
        byte[] evidence=Files.readAllBytes(orphan);
        rejected(()->store(dir).recover(run.id));
        assertArrayEquals(evidence,Files.readAllBytes(orphan));
        Files.delete(orphan); // Dispose of one injected fixture before the next fault.
        Path malformed=journal.resolve("partial-01.json");
        Files.copy(backup,malformed);
        rejected(()->store(dir).recover(run.id));
        assertArrayEquals(committed,Files.readAllBytes(malformed));
        assertArrayEquals(checkpoint,Files.readAllBytes(journal.resolve("checkpoint.json")));
        artifact("siv-r04-inventory.json",new JSONObject().put("backupOnlyAccepted",true)
                .put("backupWithUnfinishedBaseAccepted",true).put("uncommittedNewPreserved",true)
                .put("orphanBackupRejected",true).put("nonCanonicalNameRejected",true).toString()+"\n");
    }

    @Test public void resourceFloorAllowsOverheadAndRejectsElapsedOrCpuRollbackIndependently() throws Exception {
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(3,1,1,false));
        var before=archive.begin(run,run.progress,3000,200,"fixture");
        JSONObject outcome=play(run.config,0,ordinary(),20_000);
        Path journal=dir.resolve(run.id),checkpoint=journal.resolve("checkpoint.json");
        byte[] pending=Files.readAllBytes(checkpoint);
        rejected(()->archive.publish(run,before,outcome,true,0,0,2999,300,"fixture"));
        rejected(()->archive.publish(run,before,outcome,true,0,0,4000,199,"fixture"));
        assertFalse(Files.exists(journal.resolve("deal-0.json")));
        assertArrayEquals(pending,Files.readAllBytes(checkpoint));
        var first=archive.publish(run,before,outcome,true,1000,100,4000,300,"fixture");
        var waiting=archive.begin(run,first,4500,330,"fixture");
        var paused=archive.publish(run,waiting,paused(run.config,1),false,200,40,4700,370,"fixture");
        archive.finish(run,paused,"paused",5200,400,"fixture");
        var positive=store(dir).recover(run.id);
        assertEquals(5200,positive.progress.elapsed);
        assertEquals(400,positive.progress.cpu);
        Path partial=journal.resolve("partial-2.json");
        JSONObject rolled=new JSONObject(Files.readString(partial)).put("runCpuMs",299);
        seal(partial,rolled);
        byte[] evidence=Files.readAllBytes(partial),saved=Files.readAllBytes(checkpoint);
        rejected(()->store(dir).recover(run.id));
        assertArrayEquals(evidence,Files.readAllBytes(partial));
        assertArrayEquals(saved,Files.readAllBytes(checkpoint));
        artifact("siv-r05-overhead.json",new JSONObject().put("lastDurableElapsedMs",4700).put("lastDurableCpuMs",370)
                .put("checkpointElapsedMs",5200).put("checkpointCpuMs",400).put("elapsedOnlyRejected",true)
                .put("cpuOnlyRejected",true).put("journalRollbackRejected",true).toString()+"\n");
    }

    @Test public void interruptedReservationIsChargedOnceAcrossBothRecoveryBoundaries() throws Exception {
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(2,1,1,false));
        var reserved=archive.begin(run,run.progress,3500,200,"fixture");
        Path journal=dir.resolve(run.id),checkpoint=journal.resolve("checkpoint.json"),record=journal.resolve("partial-1.json");
        byte[] active=Files.readAllBytes(checkpoint);
        JSONObject undersized=new JSONObject(Files.readString(checkpoint)).put("reservedMs",reserved.reserved-1);
        seal(checkpoint,undersized);
        byte[] forged=Files.readAllBytes(checkpoint);
        rejected(()->store(dir).recover(run.id));
        assertArrayEquals(forged,Files.readAllBytes(checkpoint));
        assertFalse(Files.exists(record));
        Files.write(checkpoint,active);
        var first=store(dir).recover(run.id);
        assertEquals(reserved.reserved,first.progress.lostBudget);
        var marker=new JSONObject(Files.readString(record));
        assertTrue(marker.isNull("evaluated"));
        assertEquals(3500,marker.getLong("elapsedMs"));
        assertEquals(200,marker.getLong("runCpuMs"));
        byte[] durable=Files.readAllBytes(record);
        // Simulate process death after the interruption marker was published
        // and before the checkpoint clearing the active attempt was replaced.
        Files.write(checkpoint,active);
        var repaired=store(dir).recover(run.id);
        assertEquals(first.progress.document(first).toString(),repaired.progress.document(repaired).toString());
        var repeated=store(dir).recover(run.id);
        assertEquals(repaired.progress.document(repaired).toString(),repeated.progress.document(repeated).toString());
        assertEquals(1,repeated.progress.attempts);
        assertEquals(0,repeated.progress.evaluated);
        assertEquals(0,repeated.progress.complete);
        assertArrayEquals(durable,Files.readAllBytes(record));
        // The v1 predecessor did not retain the pre-attempt timing fields.
        marker.remove("elapsedMs");
        marker.remove("runCpuMs");
        seal(record,marker);
        assertEquals(reserved.reserved,store(dir).recover(run.id).progress.lostBudget);
        artifact("siv-r05-interruption.json",new JSONObject().put("reservationMs",reserved.reserved)
                .put("chargedMs",repeated.progress.lostBudget).put("recoveredAttempts",repeated.progress.attempts)
                .put("actualAllocations",JSONObject.NULL).put("recoveryIdempotent",true).put("legacyMarkerAccepted",true)
                .put("undersizedReservationRejected",true).toString()+"\n");
    }
}
