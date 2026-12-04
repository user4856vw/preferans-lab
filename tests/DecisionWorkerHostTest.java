package org.preferanslab;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
public final class DecisionWorkerHostTest {
    static void check(boolean b,String why){if(!b)throw new AssertionError(why);}
    static final class Control implements DecisionWorker.Control {
        final AtomicBoolean cancelled=new AtomicBoolean();final AtomicInteger closed=new AtomicInteger(),entered=new AtomicInteger(),left=new AtomicInteger();
        public void cancel(){cancelled.set(true);}public long progress(){return 17;}
        public void enter(){entered.incrementAndGet();}public void leave(){left.incrementAndGet();}
        public void close(){check(closed.incrementAndGet()==1,"double close");}
    }
    public static void main(String[] args)throws Exception{
        ThreadPoolExecutor executor=(ThreadPoolExecutor)Executors.newFixedThreadPool(1);
        BlockingQueue<Runnable> owner=new LinkedBlockingQueue<>();
        DecisionWorker w=new DecisionWorker(executor,owner::add);
        AtomicInteger delivered=new AtomicInteger();
        CountDownLatch started=new CountDownLatch(1),release=new CountDownLatch(1);
        Control a=new Control(),b=new Control(),c=new Control();
        try{
            w.submit(a,()->{started.countDown();release.await();return 1;},(v,e)->{throw new AssertionError("stale running result");});
            check(started.await(5,TimeUnit.SECONDS),"worker not started");
            w.submit(b,()->{throw new AssertionError("cancelled queued job executed");},(v,e)->{throw new AssertionError("stale queued result");});
            w.submit(c,()->3,(v,e)->{check(e==null&&v==3,"wrong result");delivered.incrementAndGet();});
            check(a.cancelled.get()&&b.cancelled.get()&&b.closed.get()==1,"replacement not cancelled");
            release.countDown();Runnable publish=owner.poll(5,TimeUnit.SECONDS);check(publish!=null,"missing completion");publish.run();
            check(delivered.get()==1&&a.closed.get()==1&&a.left.get()==1&&c.closed.get()==1,"cleanup");
            Control d=new Control(),e=new Control();
            w.submit(d,()->4,(v,x)->{throw new AssertionError("already posted stale completion");});
            Runnable stale=owner.poll(5,TimeUnit.SECONDS);check(stale!=null,"missing posted result");
            w.submit(e,()->5,(v,x)->{check(v==5&&x==null,"replacement");delivered.incrementAndGet();});
            stale.run();Runnable latest=owner.poll(5,TimeUnit.SECONDS);check(latest!=null,"missing latest");latest.run();
            Control f=new Control();w.submit(f,()->{throw new IllegalArgumentException("expected");},(v,x)->{check(x instanceof IllegalArgumentException,"error lost");delivered.incrementAndGet();});
            Runnable error=owner.poll(5,TimeUnit.SECONDS);check(error!=null,"missing error");error.run();
            Control g=new Control();w.submit(g,()->7,(v,x)->{throw new AssertionError("after close");});
            Runnable after=owner.poll(5,TimeUnit.SECONDS);check(after!=null,"missing close test");w.close();after.run();
            check(delivered.get()==3&&d.closed.get()==1&&e.closed.get()==1&&f.closed.get()==1&&g.closed.get()==1,"publication or cleanup");
            System.out.println("DECISION_WORKER_PASS");
        }finally{release.countDown();w.close();executor.shutdownNow();check(executor.awaitTermination(5,TimeUnit.SECONDS),"executor termination");}
    }
}
