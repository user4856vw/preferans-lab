package org.preferanslab;

import static org.junit.Assert.*;
import static org.preferanslab.StageTenRetirementVerification.*;

import android.content.SharedPreferences;

import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import java.nio.channels.FileChannel;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.StandardCopyOption;
import java.nio.file.StandardOpenOption;
import java.util.Map;
import java.util.concurrent.CountDownLatch;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageTenRetirementCrashVerification {
    private static final String[] STORES={TableActivity.SESSION,LabStats.ROUNDS};

    @Test public void actualRetirementCommitBoundary() throws Exception {
        Path fixture=Path.of(System.getenv("WP10_RETIREMENT_FIXTURE"));
        String stage=System.getenv("WP10_RETIREMENT_STAGE");
        boolean close=System.getenv("WP10_RETIREMENT_ACTION").equals("close");
        if(stage.equals("before")) {
            installLegacy(0,true);
            try(var screen=table(0)) {
                TableActivity t=screen.get();
                assertTrue(t.sessionReady&&t.done());
                assertTrue(prefs(LabStats.ROUNDS).edit().clear().commit());
                assertTrue(prefs(LabStats.ROUNDS).getAll().isEmpty());
                SharedPreferences.OnSharedPreferenceChangeListener listener=(store,key)->{
                    if(store.getAll().size()==1)
                        boundary(fixture,stage,close,t);
                };
                prefs(LabStats.ROUNDS).registerOnSharedPreferenceChangeListener(listener);
                confirm(t,close);
                prefs(LabStats.ROUNDS).unregisterOnSharedPreferenceChangeListener(listener);
                fail("The worker passed the index commit boundary");
            }
        } else if(stage.equals("after")) {
            restoreFiles(fixture.resolve("before"));
            assertCounts(1,0,1);
            try(var screen=table(0)) {
                TableActivity t=screen.get();
                assertTrue(t.sessionReady&&t.done());
                SharedPreferences.OnSharedPreferenceChangeListener listener=(store,key)->{
                    if(key!=null&&key.startsWith(CompetitiveSessionStore.RETIRED_PREFIX))
                        boundary(fixture,stage,close,t);
                };
                session(0).registerOnSharedPreferenceChangeListener(listener);
                confirm(t,close);
                session(0).unregisterOnSharedPreferenceChangeListener(listener);
                fail("The worker passed the session commit boundary");
            }
        } else {
            assertEquals("recover",stage);
            restoreFiles(fixture.resolve("after"));
            assertCounts(0,1,1);
            assertEquals(close,raw(0)==null);
            Map<String,String> before=receipts(0);
            assertEquals(1,before.size());
            try(var screen=table(0)) {
                assertTrue(screen.get().sessionReady);
                assertEquals(1,screen.get().dealNumber);
                assertEquals(0,screen.get().rounds.length());
                assertCounts(0,1,1);
                assertEquals(before,receipts(0));
            }
            Files.writeString(fixture.resolve("recovery-result.json"),new JSONObject()
                .put("action",close?"close":"reset").put("activeLegacy",0).put("retiredLegacy",1).put("identified",1)
                .put("id",before.keySet().iterator().next())
                .put("receiptSha256",PairedExperimentArchive.hash(before.values().iterator().next())).toString()+"\n");
        }
    }

    private static void restoreFiles(Path source) throws Exception {
        for(String store:STORES) {
            Path target=preferencesXml(store);
            assertFalse("Expected a fresh JVM preference file",Files.exists(target));
            Files.createDirectories(target.getParent());
            Files.copy(source.resolve(target.getFileName()),target);
        }
    }

    private static void boundary(Path fixture,String stage,boolean close,TableActivity t) {
        try {
            // The listener runs before the app's success callback adopts the transition.
            assertTrue(t.sessionReady&&t.done());
            assertFalse(t.isFinishing());
            boolean before=stage.equals("before");
            assertCounts(before?1:0,before?0:1,1);
            assertEquals(!before&&close,raw(0)==null);
            Path snapshot=Files.createDirectory(fixture.resolve(stage));
            for(String store:STORES) {
                Path file=preferencesXml(store);
                assertFalse(Files.exists(file.resolveSibling(file.getFileName()+".bak")));
                Path copy=Files.copy(file,snapshot.resolve(file.getFileName()));
                try(FileChannel channel=FileChannel.open(copy,StandardOpenOption.WRITE)){channel.force(true);}
            }
            Path staged=Files.writeString(fixture.resolve("ready.new"),stage);
            Files.move(staged,fixture.resolve("ready"),StandardCopyOption.ATOMIC_MOVE);
            new CountDownLatch(1).await();
            fail("Controller failed to terminate the writer");
        } catch(Exception failure) {
            throw new AssertionError(failure);
        }
    }
}
