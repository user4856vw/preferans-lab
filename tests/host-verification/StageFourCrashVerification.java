package org.preferanslab;

import static org.junit.Assert.*;

import android.util.AtomicFile;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.concurrent.CountDownLatch;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageFourCrashVerification {
    @Test public void actualProcessBoundary() throws Exception {
        Path fixture=Path.of(System.getenv("QUALIFICATION_CRASH_FIXTURE"));
        String mode=System.getenv("QUALIFICATION_CRASH_MODE");
        var archive=new AutomaticExperimentArchive(fixture.resolve("archive").toFile(),AutomaticExperimentArchive.MAX_BYTES);
        if(mode.equals("batch-before-deal")) {
            var run=archive.create(StageFourExperimentVerification.config(2,3,7,true));
            Files.writeString(fixture.resolve("run-id"),run.id);
            archive.begin(run,run.progress,0,0,"fixture");
            ready(fixture,mode);
        }
        String id=Files.readString(fixture.resolve("run-id"));
        Path journal=fixture.resolve("archive").resolve(id);
        var run=archive.recover(id);
        if(mode.equals("batch-record-temporary")) {
            assertEquals(0,run.progress.next);
            assertEquals(1,run.progress.attempts);
            assertTrue(Files.isRegularFile(journal.resolve("partial-1.json")));
            archive.begin(run,run.progress,0,0,"fixture");
            var staging=new AtomicFile(journal.resolve("deal-0.json").toFile());
            try(var stream=staging.startWrite()){
                stream.write(new byte[]{'{','"','b'});
                stream.getFD().sync();
                assertArrayEquals(new byte[]{'{','"','b'},Files.readAllBytes(journal.resolve("deal-0.json.new")));
                ready(fixture,mode);
            }
        }
        if(mode.equals("batch-record-published")) {
            assertEquals(0,run.progress.next);
            assertEquals(2,run.progress.attempts);
            assertFalse(Files.exists(journal.resolve("deal-0.json")));
            assertTrue(Files.isRegularFile(journal.resolve("partial-2.json")));
            var pending=archive.begin(run,run.progress,0,0,"fixture");
            JSONObject expected=StageFourExperimentVerification.play(run.config,0,StageFourExperimentVerification.ordinary(),20_000);
            archive.appendOutcome(run,pending,expected,true,0,0,0,0,"fixture");
            assertEquals(0,run.progress.next); // Still the durable pre-publication checkpoint.
            assertTrue(Files.isRegularFile(journal.resolve("deal-0.json")));
            ready(fixture,mode);
        }
        assertEquals("recover",mode);
        assertEquals("interrupted",run.progress.state);
        assertEquals(1,run.progress.complete);
        assertEquals(1,run.progress.next);
        assertEquals(0,run.progress.failed);
        assertEquals(3,run.progress.attempts);
        assertFalse(Files.exists(journal.resolve("deal-1.json")));
        var record=archive.deal(run,0);
        assertEquals(StageFourExperimentVerification.play(run.config,0,StageFourExperimentVerification.ordinary(),20_000).toString(),
                record.outcome.toString());
        assertEquals(record.evaluated,run.progress.evaluated);
        var again=archive.recover(id);
        assertEquals(run.progress.document(run).toString(),again.progress.document(again).toString());
        Files.writeString(fixture.resolve("recovery-result.json"),run.progress.document(run)
                .put("record",PairedExperimentArchive.hash(record.document.toString())).toString()+"\n");
    }

    private static void ready(Path fixture,String mode) throws Exception {
        Path staged=Files.createTempFile(fixture,"ready-",".tmp");
        Files.writeString(staged,mode);
        Files.move(staged,fixture.resolve("ready"),StandardCopyOption.ATOMIC_MOVE);
        new CountDownLatch(1).await();
        fail("controller did not terminate the writer");
    }
}
