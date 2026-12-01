package org.preferanslab;
import org.junit.Test;
import static org.junit.Assert.*;
public class WorkerLimitsTest {
    @Test public void heterogeneousDevices(){
        assertEquals(1,WorkerLimits.cpuLimit(1,-1));
        assertEquals(1,WorkerLimits.cpuLimit(8,2));
        assertEquals(5,WorkerLimits.cpuLimit(8,6));
        assertEquals(3,WorkerLimits.cpuLimit(4,8));
        assertEquals(3,WorkerLimits.memoryLimit(300,100,100));
        assertEquals(1,WorkerLimits.memoryLimit(50,100,100));
        assertEquals(1,WorkerLimits.memoryLimit(-1,100,100));
    }
    @Test public void safeLimits(){
        assertEquals(3,WorkerLimits.allowed(7,4,3,4,0,.4f,false,false));
        assertEquals(1,WorkerLimits.allowed(7,4,1,4,0,.4f,false,false));
        assertEquals(1,WorkerLimits.allowed(7,4,3,4,-1,.4f,false,false));
        assertEquals(1,WorkerLimits.allowed(7,4,3,4,0,Float.NaN,false,false));
        assertEquals(1,WorkerLimits.allowed(7,4,3,4,2,.4f,false,false));
        assertEquals(1,WorkerLimits.allowed(7,4,3,4,0,.4f,true,false));
        assertTrue(WorkerLimits.pauseAuto(3,Float.NaN,false));
        assertTrue(WorkerLimits.pauseAuto(0,1f,false));
        assertTrue(WorkerLimits.pauseAuto(-1,Float.NaN,true));
        assertFalse(WorkerLimits.pauseAuto(-1,Float.NaN,false));
    }
}
