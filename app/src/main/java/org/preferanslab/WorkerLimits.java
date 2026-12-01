package org.preferanslab;

// Pure device-independent policy. All byte counts are measured/reported by
// the platform or native code. No device-model exceptions.
final class WorkerLimits {
    static final int UNKNOWN=-1, MODERATE=2, SEVERE=3;
    static int cpuLimit(int runtime,int affinity){
        int n=Math.max(1,runtime);if(affinity>0)n=Math.min(n,affinity);
        // Keep one logical CPU worth of scheduling capacity for UI/system.
        // This is a conservative budget, not CPU affinity or a guarantee.
        return Math.max(1,n-1);
    }
    static int memoryLimit(long available,long threshold,long workerBytes){
        if(available<0||threshold<0||workerBytes<=0)return 1;
        // The current serial solver is already part of the baseline process.
        // Only additional workers count against the reported remaining memory.
        long additional=Math.max(0,available-threshold)/workerBytes;
        return (int)Math.min(Integer.MAX_VALUE,1+Math.min(additional,Integer.MAX_VALUE-1L));
    }
    static boolean pauseAuto(int status,float headroom,boolean lowMemory){
        return lowMemory||status>=SEVERE||(Float.isFinite(headroom)&&headroom>=1f);
    }
    static int allowed(int cpu,int memory,int verified,int userCap,int status,float headroom,boolean saver,boolean lowMemory){
        if(pauseAuto(status,headroom,lowMemory))return 1;
        if(saver||status<0||status>=MODERATE||!Float.isFinite(headroom))return 1;
        return Math.max(1,Math.min(Math.min(cpu,memory),Math.min(verified,userCap)));
    }
}
