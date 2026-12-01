package org.preferanslab;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import org.junit.Test;
import org.junit.runner.RunWith;
import static org.junit.Assert.*;
@RunWith(AndroidJUnit4.class)
public class DeviceResourceTest {
    @Test public void deviceResourceDiscovery(){
        DeviceResources.Snapshot s=LabApplication.resources.read();
        android.util.Log.i("PreferansLab","Device resource probe: "+s.report());
        assertTrue(s.runtime>=1);assertTrue(s.affinity==-1||s.affinity>=1);
        assertTrue("Native allocation size must be available",s.tableBytes>0);
        assertTrue(s.cpuLimit>=1);assertTrue(s.memoryLimit>=1);assertEquals(1,s.workers);
        assertTrue(s.report().contains("Private TT per solver"));
    }
}
