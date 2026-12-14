package org.preferanslab;

import static org.junit.Assert.*;

import android.content.ContextWrapper;
import android.util.AtomicFile;
import java.io.File;
import java.io.IOException;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.util.ArrayList;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.atomic.AtomicBoolean;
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
public class CrashJournalVerification {
    private static void publishReady(Path fixture, String mode) throws IOException {
        Path temporary = Files.createTempFile(fixture, "ready-", ".tmp");
        try {
            Files.writeString(temporary, mode);
            Files.move(temporary, fixture.resolve("ready"), StandardCopyOption.ATOMIC_MOVE);
        } catch (AtomicMoveNotSupportedException failure) {
            throw new IOException("Atomic readiness marker publication is unsupported", failure);
        } finally {
            Files.deleteIfExists(temporary);
        }
    }

    @Test public void actualCrashBoundaryThenFreshProcessRecovery() throws Exception {
        Path fixture=Path.of(System.getenv("QUALIFICATION_CRASH_FIXTURE"));
        String mode=System.getenv("QUALIFICATION_CRASH_MODE");
        var context=new ContextWrapper(RuntimeEnvironment.getApplication()) {
            @Override public File getFilesDir(){return fixture.toFile();}
        };
        var archive=new PairedExperimentArchive(context);
        if ("committed-before-header".equals(mode)) {
            var c=new PairedExperiment.Config(2,7,4,6,4,true,PairedExperiment.UNIFORM,
                PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.MEAN);
            var records=new ArrayList<String>();
            assertEquals(0,PairedExperiment.execute(c.deals,c.budget,c.cards,c.seed,c.trump,c.misere,
                c.sampling,c.a,c.b,c.opponents,new AtomicBoolean(),20000,records::add));
            String id=archive.createId();
            archive.create(id,c,new PairedExperiment.Tally());
            archive.append(id,0,records.get(0),0);
            Files.writeString(fixture.resolve("run-id"),id);
            publishReady(fixture,mode);
            new CountDownLatch(1).await();
            fail("controller did not terminate the writer");
        }
        String id=Files.readString(fixture.resolve("run-id"));
        Path journal=fixture.resolve("paired-experiments-v1").resolve(id);
        if (mode.equals("record-temporary") || mode.equals("manifest-temporary")) {
            Path target=journal.resolve(mode.equals("record-temporary")?"deal-1.json":"manifest.json");
            var staging=new AtomicFile(target.toFile());
            try (var stream=staging.startWrite()) {
                stream.write(new byte[]{'{','"','b'});
                stream.getFD().sync();
                assertArrayEquals(new byte[]{'{','"','b'},Files.readAllBytes(Path.of(target+".new")));
                publishReady(fixture,mode);
                new CountDownLatch(1).await();
            }
            fail("controller did not terminate the writer");
        }
        assertEquals("recover",mode);
        assertEquals(id,archive.runs().get(0));
        assertFalse(Files.exists(journal.resolve("deal-1.json")));
        byte[] raw=Files.readAllBytes(journal.resolve("deal-0.json"));
        JSONObject found=archive.manifest(id);
        assertEquals("interrupted",found.getString("state"));
        assertEquals(1,found.getJSONObject("summary").getInt("completed"));
        assertEquals(3,found.getJSONObject("summary").getInt("comparisons"));
        assertEquals(found.toString(),archive.manifest(id).toString());
        assertEquals(0,archive.deal(id,0).getJSONObject("deal").getInt("index"));
        assertArrayEquals(raw,Files.readAllBytes(journal.resolve("deal-0.json")));
        assertTrue(archive.imported().isEmpty());
        Files.writeString(fixture.resolve("recovery-result.json"),found.toString()+"\n");
    }
}
