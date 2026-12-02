package org.preferanslab;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.runner.RunWith;
import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class EngineDiagnosticsTest {
    @Test public void loadedSnapshotAndScreen() throws Exception {
        assertTrue("verified assets must load",LabApplication.awaitEndgames(60));
        long[] snapshot=EngineDiagnosticsActivity.nativeSnapshot();
        assertNotNull("idle snapshot",snapshot);
        assertEquals(12,snapshot.length);assertEquals(1,snapshot[0]);
        assertEquals(1,snapshot[4]);assertEquals(325368,snapshot[5]);
        assertEquals(1,snapshot[8]);assertEquals(10559952,snapshot[9]);
        // Asset loader has completed and this isolated call starts no search.
        long[] second=EngineDiagnosticsActivity.nativeSnapshot();assertArrayEquals(snapshot,second);
        assertTrue(EngineDiagnosticsActivity.nativeRevision().matches("[0-9a-f]{40}|unknown"));
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        Intent i=new Intent(c,EngineDiagnosticsActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        Activity a=InstrumentationRegistry.getInstrumentation().startActivitySync(i);
        try{
            InstrumentationRegistry.getInstrumentation().waitForIdleSync();
            assertTrue(a instanceof EngineDiagnosticsActivity);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                assertFalse(a.isFinishing());
                assertNotNull(a.findViewById(android.R.id.content));
            });
        }finally{InstrumentationRegistry.getInstrumentation().runOnMainSync(a::finish);}
    }
}
