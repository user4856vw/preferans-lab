package org.preferanslab;

import android.app.Application;
import android.content.res.AssetManager;
import android.util.Log;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

public final class LabApplication extends Application {
    static { System.loadLibrary("preferans_jni"); }
    private static native void installEndgame(AssetManager assets,int depth);
    private static final CountDownLatch loaded=new CountDownLatch(1);
    private static volatile int loadedMask;
    private static volatile String loadError3,loadError4;
    static String endgameLoadError(int depth){return depth==3?loadError3:loadError4;}
    static boolean endgamesLoadFinished(){return loaded.getCount()==0;}
    static DeviceResources resources;
    public static boolean awaitEndgames(long seconds) throws InterruptedException {
        return loaded.await(seconds,TimeUnit.SECONDS)&&loadedMask==((1<<3)|(1<<4));
    }
    @Override public void onCreate(){
        super.onCreate();
        resources=new DeviceResources(this);
        // Keep the first frame responsive. Until verified assets are loaded,
        // the exact native solver continues normally, without tablebase.
        Thread t=new Thread(()->{
            try{
                for(int depth:new int[]{3,4}){
                    try{installEndgame(getAssets(),depth);loadedMask|=1<<depth;}
                    catch(RuntimeException|LinkageError e){
                        String message=e.getMessage()==null?e.getClass().getSimpleName():e.getMessage();
                        if(depth==3)loadError3=message;else loadError4=message;
                        Log.e("PreferansLab","Exact endgame database unavailable: "+depth,e);
                    }
                }
            }finally{loaded.countDown();}
        },"endgame-loader");
        t.setDaemon(true);t.start();
    }
}
