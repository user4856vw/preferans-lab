package org.preferanslab;

import static org.junit.Assert.*;
import java.nio.file.Files;
import java.nio.file.Path;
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
public class StageTenCompatibilityVerification {
    @Test public void unidentifiedInterruptedJournalIsInspectableWithoutMutationOrResume() throws Exception {
        Path root=Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"wp10-old-");
        AutomaticExperimentArchive archive=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
        AutomaticExperiment.Config config=new AutomaticExperiment.Config(2,1,1,4,false,16417L,496913L,PairedExperiment.VOTE);
        AutomaticExperimentArchive.Run run=archive.create(config);
        archive.begin(run,run.progress,0,0,"host");
        Path directory=root.resolve(run.id);
        Path identity=directory.resolve("identity.json"), checkpoint=directory.resolve("checkpoint.json");
        JSONObject old=AutomaticExperimentArchive.readSealed(identity.toFile(),AutomaticExperimentArchive.RUN_SCHEMA);
        old.remove("engine");
        old.put("schema",AutomaticExperimentArchive.LEGACY_RUN_SCHEMA);
        Files.writeString(identity,new JSONObject(old.toString())
                .put("sha256",PairedExperimentArchive.hash(old.toString())).toString());
        JSONObject active=AutomaticExperimentArchive.readSealed(checkpoint.toFile(),AutomaticExperimentArchive.CHECKPOINT_SCHEMA);
        active.put("identity",PairedExperimentArchive.hash(old.toString()));
        Files.writeString(checkpoint,new JSONObject(active.toString())
                .put("sha256",PairedExperimentArchive.hash(active.toString())).toString());
        byte[] before=Files.readAllBytes(checkpoint);
        AutomaticExperimentArchive.Run read=archive.recover(run.id);
        assertEquals("interrupted",read.progress.state);
        assertFalse("Unknown engine provenance cannot be used for continuation",read.canResume());
        assertArrayEquals("Inspection cannot repair an unidentified experiment in place",before,Files.readAllBytes(checkpoint));
        assertFalse(Files.exists(directory.resolve("partial-1.json")));
    }

    @Test public void sameEngineCanRecoverAndContinueWithExactIndexedDeal() throws Exception {
        Path root=Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"wp10-compatible-");
        AutomaticExperimentArchive original=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
        AutomaticExperiment.Config config=new AutomaticExperiment.Config(2,1,1,4,false,16417L,496913L,PairedExperiment.VOTE);
        AutomaticExperimentArchive.Run run=original.create(config);
        AutomaticExperimentArchive.Progress before=original.begin(run,run.progress,2,1,"host");
        JSONObject first=play(config,0);
        original.appendOutcome(run,before,first,true,2,1,4,2,"host");

        // Fresh instance represents another build with the same declared engine.
        AutomaticExperimentArchive successor=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES,
                ExperimentEngineIdentity.current());
        AutomaticExperimentArchive.Run resumed=successor.resume(run.id);
        assertTrue(resumed.canResume());
        assertEquals(1,resumed.progress.complete);
        assertEquals(1,resumed.progress.next);
        org.junit.Assert.assertThrows(org.json.JSONException.class,()->AutomaticExperimentArchive.readSealed(
                root.resolve(run.id).resolve("identity.json").toFile(),AutomaticExperimentArchive.LEGACY_RUN_SCHEMA));
        assertEquals(1,successor.resume(run.id).progress.complete);
        assertEquals(first.getJSONArray("path").toString(),successor.deal(resumed,0).outcome.getJSONArray("path").toString());
        String expected=play(config,1).toString();
        AutomaticExperimentArchive.Progress second=successor.begin(resumed,resumed.progress,4,2,"host");
        JSONObject actual=play(resumed.config,second.next);
        assertEquals(expected,actual.toString());
        successor.publish(resumed,second,actual,true,2,1,6,3,"host");
        assertEquals(2,successor.recover(run.id).progress.complete);
    }

    @Test public void incompatibleBuildCannotMutateEvenAfterVerifiedReplay() throws Exception {
        Path root=Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"wp10-incompatible-");
        AutomaticExperimentArchive original=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
        AutomaticExperiment.Config config=new AutomaticExperiment.Config(2,1,1,4,false,16417L,496913L,PairedExperiment.VOTE);
        AutomaticExperimentArchive.Run run=original.create(config);
        AutomaticExperimentArchive.Progress before=original.begin(run,run.progress,0,0,"host");
        JSONObject first=play(config,0);
        original.appendOutcome(run,before,first,true,0,0,0,0,"host");
        Path checkpoint=root.resolve(run.id).resolve("checkpoint.json");
        byte[] checkpointBytes=Files.readAllBytes(checkpoint);
        AutomaticExperimentArchive other=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES,
                new ExperimentEngineIdentity("c".repeat(64),"host-incompatible"));
        AutomaticExperimentArchive.Run visible=other.recover(run.id);
        assertFalse(visible.canResume());
        assertEquals(1,visible.progress.complete);
        assertEquals(first.getJSONArray("path").toString(),other.deal(visible,0).outcome.getJSONArray("path").toString());
        org.junit.Assert.assertThrows(java.io.IOException.class,()->other.resume(run.id));
        org.junit.Assert.assertThrows(java.io.IOException.class,()->other.begin(visible,visible.progress,0,0,"host"));
        assertArrayEquals(checkpointBytes,Files.readAllBytes(checkpoint));
        assertEquals(first.toString(),play(config,0).toString());
        assertNotEquals(run.id,other.create(config).id);
    }

    @Test public void unfinishedInitializationIsInvisibleAndNeverSubstitutesAnotherRun() throws Exception {
        Path root=Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"wp10-initialize-");
        AutomaticExperimentArchive archive=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
        AutomaticExperiment.Config config=new AutomaticExperiment.Config(2,1,1,4,false,16417L,496913L,PairedExperiment.VOTE);
        AutomaticExperimentArchive.Run staged=archive.create(config);
        Path identity=root.resolve(staged.id).resolve("identity.json");
        Files.move(identity,identity.resolveSibling("identity.json.new"));
        assertFalse(archive.runs().contains(staged.id));
        org.junit.Assert.assertThrows(java.io.IOException.class,()->archive.resume(staged.id));
        AutomaticExperimentArchive.Run committed=archive.create(config);
        assertEquals(java.util.Collections.singletonList(committed.id),archive.runs());
        assertTrue(Files.isRegularFile(identity.resolveSibling("identity.json.new")));
    }

    private static JSONObject play(AutomaticExperiment.Config c,int ordinal) throws Exception {
        AutomaticExperiment.Control control=new AutomaticExperiment.Control(()->{
            DeviceResources.Snapshot snapshot=new DeviceResources.Snapshot();
            snapshot.status=0;
            snapshot.headroom=Float.NaN;
            return snapshot;
        });
        String result=AutomaticExperiment.executeDeal(c.count,ordinal,c.cards,c.budget,c.dealSeed,c.analysisSeed,
                c.trump,c.misere,c.policy,control,20000L);
        JSONObject outcome=new JSONObject(result);
        assertEquals("complete",outcome.getString("status"));
        return outcome;
    }
}
