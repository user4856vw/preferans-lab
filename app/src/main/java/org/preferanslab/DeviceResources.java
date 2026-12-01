package org.preferanslab;

import android.app.ActivityManager;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.BatteryManager;
import android.os.Build;
import android.os.PowerManager;
import android.os.SystemClock;
import java.util.Locale;

final class DeviceResources {
    private static native int affinityCount();
    private static native long solverTableBytes();
    private final Context app;
    private final PowerManager power;
    private final ActivityManager memory;
    private long headroomAt=-1;
    private float headroom=Float.NaN;
    DeviceResources(Context context){
        app=context.getApplicationContext();
        power=(PowerManager)app.getSystemService(Context.POWER_SERVICE);
        memory=(ActivityManager)app.getSystemService(Context.ACTIVITY_SERVICE);
    }
    static final class Snapshot {
        int runtime,affinity,status,cpuLimit,memoryLimit,workers;
        long available,threshold,tableBytes;
        float headroom,battery;
        boolean saver,lowMemory;
        boolean pauseAuto(){return WorkerLimits.pauseAuto(status,headroom,lowMemory);}
        String report(){
            return String.format(Locale.ROOT,
                "Android API: %d\nABI: %s\nLogical CPUs (runtime): %d\nCPU affinity: %s\nCPU worker budget: %d\nAvailable RAM: %.1f MiB\nSystem low-memory threshold: %.1f MiB\nPrivate TT per solver: %.2f MiB\nMemory budget (TT-only upper bound): %d\nThermal status: %s\nThermal headroom (10 s forecast): %s\nBattery temperature: %s\nPower saver: %s\nLow memory: %s\nVerified active solver workers: %d",
                Build.VERSION.SDK_INT,Build.SUPPORTED_ABIS.length==0?"unknown":Build.SUPPORTED_ABIS[0],runtime,affinity>0?Integer.toString(affinity):"unavailable",cpuLimit,
                available/1048576.,threshold/1048576.,tableBytes/1048576.,memoryLimit,status<0?"unavailable":Integer.toString(status),
                Float.isFinite(headroom)?String.format(Locale.ROOT,"%.3f",headroom):"unavailable",
                Float.isFinite(battery)?String.format(Locale.ROOT,"%.1f °C (battery, not CPU)",battery):"unavailable",saver,lowMemory,workers);
        }
    }
    synchronized Snapshot read(){
        Snapshot s=new Snapshot();
        s.runtime=Runtime.getRuntime().availableProcessors();s.affinity=-1;s.tableBytes=-1;
        try{s.affinity=affinityCount();s.tableBytes=solverTableBytes();}catch(LinkageError ignored){}
        s.available=-1;s.threshold=-1;
        if(memory!=null){
            try{ActivityManager.MemoryInfo m=new ActivityManager.MemoryInfo();memory.getMemoryInfo(m);
                s.available=m.availMem;s.threshold=m.threshold;s.lowMemory=m.lowMemory;}catch(RuntimeException ignored){}
        }
        s.status=WorkerLimits.UNKNOWN;s.headroom=Float.NaN;s.battery=Float.NaN;
        if(power!=null){
            try{s.saver=power.isPowerSaveMode();}catch(RuntimeException ignored){}
            if(Build.VERSION.SDK_INT>=29){try{s.status=power.getCurrentThermalStatus();}catch(RuntimeException ignored){}}
            if(Build.VERSION.SDK_INT>=30){
                // Android documents rate limiting at 10 seconds. Cache even
                // unavailable/NaN results; never turn NaN into zero load.
                long now=SystemClock.elapsedRealtime();
                if(headroomAt<0||now-headroomAt>=10000){
                    headroomAt=now;try{headroom=power.getThermalHeadroom(10);}catch(RuntimeException ex){headroom=Float.NaN;}
                }
                s.headroom=headroom;
            }
        }
        try{Intent b=app.registerReceiver(null,new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
            if(b!=null&&b.hasExtra(BatteryManager.EXTRA_TEMPERATURE))s.battery=b.getIntExtra(BatteryManager.EXTRA_TEMPERATURE,0)/10f;
        }catch(RuntimeException ignored){}
        s.cpuLimit=WorkerLimits.cpuLimit(s.runtime,s.affinity);
        s.memoryLimit=WorkerLimits.memoryLimit(s.available,s.threshold,s.tableBytes);
        // Explicit gate: one is the only validated in-process worker today.
        // TT-only memory limit is diagnostic, NOT sufficient to approve N workers.
        s.workers=WorkerLimits.allowed(s.cpuLimit,s.memoryLimit,1,1,s.status,s.headroom,s.saver,s.lowMemory);
        return s;
    }
}
