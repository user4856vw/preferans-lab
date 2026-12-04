package org.preferanslab;

import java.util.concurrent.*;
import java.util.function.Consumer;

// Owner-thread API. All completions are dispatched onto the same owner.
// One verified process-wide decision worker; no concurrent solver fan-out.
final class DecisionWorker implements AutoCloseable {
    interface Control extends AutoCloseable {
        void cancel(); long progress(); void enter(); void leave(); void close();
    }
    interface Work<T> { T run() throws Exception; }
    interface Completion<T> { void done(T value, Exception error); }
    private static final ThreadPoolExecutor SERIAL=new ThreadPoolExecutor(1,1,0L,TimeUnit.MILLISECONDS,
        new LinkedBlockingQueue<>(),r->{Thread t=new Thread(r,"preferans-decision");t.setDaemon(true);t.setPriority(Thread.NORM_PRIORITY-1);return t;});
    private final ThreadPoolExecutor executor;
    private final Consumer<Runnable> dispatch;
    private Request<?> current;
    private boolean closed;
    DecisionWorker(Consumer<Runnable> dispatcher){this(SERIAL,dispatcher);}
    DecisionWorker(ThreadPoolExecutor executor,Consumer<Runnable> dispatcher){this.executor=executor;this.dispatch=dispatcher;}
    synchronized <T> void submit(Control control,Work<T> work,Completion<T> completion){
        if(closed){control.close();throw new IllegalStateException("decision worker closed");}
        cancel();Request<T> r=new Request<>(control,work,completion);current=r;
        try{executor.execute(r);}catch(RuntimeException e){current=null;control.close();throw e;}
    }
    synchronized void cancel(){
        Request<?> r=current;current=null;
        if(r==null)return;
        r.cancelled=true;r.control.cancel();
        // Removing a queued job means its finally block will never run.
        // Running jobs own cleanup until their native call returns.
        if(executor.remove(r))r.control.close();
    }
    synchronized long progress(){return current==null?0:current.control.progress();}
    @Override public synchronized void close(){closed=true;cancel();}
    private synchronized <T> void deliver(Request<T> r,T value,Exception error){
        if(closed||current!=r||r.cancelled)return;
        current=null;r.completion.done(value,error);
    }
    private final class Request<T> implements Runnable {
        final Control control;final Work<T> work;final Completion<T> completion;
        volatile boolean cancelled;
        Request(Control c,Work<T> w,Completion<T> completion){control=c;work=w;this.completion=completion;}
        @Override public void run(){
            T value=null;Exception error=null;boolean entered=false;
            try{
                if(cancelled)return;
                control.enter();entered=true;
                if(cancelled)return;
                value=work.run();
            }catch(Exception e){error=e;}
            finally{try{if(entered)control.leave();}finally{control.close();}}
            if(cancelled)return;
            final T v=value;final Exception e=error;
            dispatch.accept(()->deliver(this,v,e));
        }
    }
}
