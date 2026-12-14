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
}
