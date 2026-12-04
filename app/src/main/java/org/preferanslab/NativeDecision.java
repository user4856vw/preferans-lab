package org.preferanslab;

// Registry IDs, not raw pointers; cancel/release/progress may race safely.
// The worker's native scope retains ownership until the JNI call exits.
final class NativeDecision implements DecisionWorker.Control {
    static {System.loadLibrary("preferans_jni");}
    private static native long create();
    private static native void cancelNative(long id);
    private static native long progressNative(long id);
    private static native boolean enterNative(long id);
    private static native void leaveNative();
    private static native void releaseNative(long id);
    private long id=create();
    @Override public synchronized void cancel(){if(id!=0)cancelNative(id);}
    @Override public synchronized long progress(){return id==0?0:progressNative(id);}
    @Override public synchronized void enter(){if(id==0||!enterNative(id))throw new IllegalStateException("native decision scope unavailable");}
    @Override public void leave(){leaveNative();}
    @Override public synchronized void close(){if(id!=0){releaseNative(id);id=0;}}
}
