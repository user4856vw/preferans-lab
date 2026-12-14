package org.preferanslab;

import static org.junit.Assert.*;
import java.lang.management.ManagementFactory;
import java.nio.file.Files;
import java.nio.file.Path;
import org.json.JSONArray;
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
public class StageTenRecoveryMeasurement {
    @Test public void verificationAndRecoveryMeasureOneAndOneThousandCommittedDeals() throws Exception {
        JSONArray samples=new JSONArray();
        var processor=ManagementFactory.getThreadMXBean();
        for(int count:new int[]{1,1000}) {
            Path root=Files.createTempDirectory(RuntimeEnvironment.getApplication().getCacheDir().toPath(),"wp10-measure-");
            var archive=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
            var config=new AutomaticExperiment.Config(count,1,1,4,false,16417L,496913L,PairedExperiment.VOTE);
            var run=archive.create(config);
            var control=new AutomaticExperiment.Control(()->{
                DeviceResources.Snapshot device=new DeviceResources.Snapshot();
                device.status=0;
                device.headroom=Float.NaN;
                return device;
            });
            var worker=new AutomaticExperiment.Worker(archive,run,control);
            worker.perform();
            assertEquals("",worker.storageError);
            assertEquals(count,worker.progress.complete);
            assertEquals(0,worker.progress.evaluated);
            for (int repeat=0;repeat<3;repeat++) {
                long wall=System.nanoTime(), cpu=processor.getCurrentThreadCpuTime();
                for(int ordinal=0;ordinal<count;ordinal++)assertEquals(3,archive.deal(run,ordinal).path.length);
                long verifyNs=System.nanoTime()-wall, verifyCpu=processor.getCurrentThreadCpuTime()-cpu;
                wall=System.nanoTime();cpu=processor.getCurrentThreadCpuTime();
                var recovered=new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES).recover(run.id);
                long recoverNs=System.nanoTime()-wall, recoverCpu=processor.getCurrentThreadCpuTime()-cpu;
                assertEquals(count,recovered.progress.complete);
                assertEquals(worker.progress.attempts,recovered.progress.attempts);
                samples.put(new JSONObject().put("deals",count).put("repetition",repeat+1)
                    .put("verifiedMoves",3*count).put("sampledAllocations",0)
                    .put("verifiedReadNs",verifyNs).put("verifiedReadThreadCpuNs",verifyCpu)
                    .put("recoveryNs",recoverNs).put("recoveryThreadCpuNs",recoverCpu));
            }
        }
        System.out.println("WP10_RECOVERY_MEASUREMENTS "+samples);
    }
}
