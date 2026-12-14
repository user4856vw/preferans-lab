package org.preferanslab;

import android.content.Context;
import android.os.Process;
import android.os.SystemClock;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.util.concurrent.atomic.AtomicBoolean;

/** Local, serial experiment runner. It publishes only completed six-arm deals. */
final class PairedExperiment {
    static { System.loadLibrary("preferans_jni"); }
    static final String VOTE = "voting@1", MEAN = "expected-tricks@1";
    static final String UNIFORM = "uniform-distinct@1", LEGACY = "legacy-replacement@1";
    static final long DEADLINE_MS = 30 * 60 * 1000L;
    private static volatile Run current;

    static native String registry();
    static native int execute(int deals, int budget, int cards, long seed, int trump, boolean misere,
        String sampling, String a, String b, String opponents, AtomicBoolean cancel, long limitMs, Sink sink);
    interface Sink { void accept(String deal) throws JSONException, IOException; }

    static final class Config {
        final int deals, budget, cards, trump;
        final long seed;
        final boolean misere;
        final String sampling, a, b, opponents;

        Config(int deals, int budget, int cards, long seed, int trump, boolean misere,
               String sampling, String a, String b, String opponents) {
            if (deals < 1 || deals > 10000 || budget < 1 || budget > 10000 || cards < 1 || cards > 10 ||
                trump < 0 || trump > 4 || (misere && trump != 4) ||
                !(UNIFORM.equals(sampling) || LEGACY.equals(sampling)) ||
                !policy(a) || !policy(b) || !policy(opponents))
                throw new IllegalArgumentException("Недопустимые параметры парного эксперимента");
            this.deals = deals;
            this.budget = budget;
            this.cards = cards;
            this.seed = seed;
            this.trump = trump;
            this.misere = misere;
            this.sampling = sampling;
            this.a = a;
            this.b = b;
            this.opponents = opponents;
        }

        private static boolean policy(String id) { return VOTE.equals(id) || MEAN.equals(id); }

        static Config read(JSONObject data) throws JSONException {
            return new Config(DealArchive.integer(data,"deals"), DealArchive.integer(data,"budget"),
                DealArchive.integer(data,"cards"), Long.parseLong(PairedExperimentArchive.string(data,"seed")),
                DealArchive.integer(data,"trump"), DealArchive.flag(data,"misere"), PairedExperimentArchive.string(data,"sampling"),
                PairedExperimentArchive.string(data,"a"), PairedExperimentArchive.string(data,"b"),
                PairedExperimentArchive.string(data,"opponents"));
        }

        JSONObject document() throws JSONException {
            return new JSONObject().put("deals",deals).put("budget",budget).put("cards",cards).put("seed",Long.toString(seed))
                .put("trump",trump).put("misere",misere).put("sampling",sampling).put("a",a).put("b",b).put("opponents",opponents)
                .put("dealProtocol",LEGACY.equals(sampling)?"legacy-interleaved@1":"separate-streams@1")
                .put("informationModel","synthetic-post-discard@1").put("objective","actor-signed-declarer-tricks@1");
        }
    }

    static final class Tally {
        int completed, wins, ties, losses, differentLines;
        long sum, squares;

        void add(JSONObject deal, int cards) throws JSONException {
            JSONArray seats = deal.getJSONArray("seats");
            if (seats.length()!=3 || DealArchive.integer(deal,"index")!=completed)
                throw new JSONException("invalid complete paired-deal sequence");
            int total=0, w=0, t=0, l=0, diverged=0;
            for (int seat=0;seat<3;seat++) {
                JSONObject pair=seats.getJSONObject(seat);
                int delta=DealArchive.integer(pair,"delta"), first=DealArchive.integer(pair,"firstDivergence");
                if (seat!=DealArchive.integer(pair,"tested") || Math.abs((long)delta)>cards || first< -1 || first>=3*cards)
                    throw new JSONException("invalid seat outcome");
                total+=delta;
                if (delta>0) w++; else if (delta<0) l++; else t++;
                if (first>=0) diverged++;
            }
            completed++;
            wins+=w;
            ties+=t;
            losses+=l;
            sum+=total;
            squares+=(long)total*total;
            differentLines+=diverged;
        }

        JSONObject document() throws JSONException {
            Object mean=JSONObject.NULL, se=JSONObject.NULL, low=JSONObject.NULL, high=JSONObject.NULL;
            if (completed>0) mean=sum/(3.0*completed);
            if (completed>1) {
                double error=Math.sqrt(Math.max(0,squares-(double)sum*sum/completed)/(completed-1)/completed)/3;
                se=error;
                low=(double)mean-1.959963984540054*error;
                high=(double)mean+1.959963984540054*error;
            }
            return new JSONObject().put("completed",completed).put("comparisons",3*completed)
                .put("wins",wins).put("ties",ties).put("losses",losses).put("differentLines",differentLines)
                .put("sumSeatDeltas",sum).put("sumSquaredDealTotals",squares)
                .put("meanSignedDelta",mean).put("clusterSE",se).put("normal95Low",low).put("normal95High",high)
                .put("intervalMethod","normal-approximation-on-deal-means@1");
        }

        static Tally read(JSONObject data) throws JSONException {
            Tally t=new Tally();
            t.completed=DealArchive.integer(data,"completed");
            t.wins=DealArchive.integer(data,"wins");
            t.ties=DealArchive.integer(data,"ties");
            t.losses=DealArchive.integer(data,"losses");
            t.differentLines=DealArchive.integer(data,"differentLines");
            t.sum=DealArchive.integral(data.get("sumSeatDeltas"));
            t.squares=DealArchive.integral(data.get("sumSquaredDealTotals"));
            if (t.completed<0 || t.completed>10000 || t.wins<0 || t.ties<0 || t.losses<0 ||
                (long)t.wins+t.ties+t.losses!=3L*t.completed || t.differentLines<0 || t.differentLines>3*t.completed ||
                t.sum< -30L*t.completed || t.sum>30L*t.completed || t.squares<0 || t.squares>900L*t.completed ||
                t.sum*t.sum>t.completed*t.squares) throw new JSONException("invalid deal-cluster totals");
            return t;
        }
    }

    static synchronized Run start(Context context, Config config) throws IOException, JSONException {
        if (current!=null && current.running) throw new IOException("Эксперимент уже выполняется");
        Run run;
        synchronized(PairedExperimentArchive.class) {
            run=new Run(context.getApplicationContext(),config);
            current=run;
        }
        new Thread(run::perform,"paired-experiment").start();
        return run;
    }

    static Run current() { return current; }

    static final class Run {
        final PairedExperimentArchive archive;
        final String id;
        final Config config;
        final AtomicBoolean cancelled=new AtomicBoolean();
        final Context app;
        volatile JSONObject snapshot;
        volatile boolean running=true;
        volatile String storageError="";
        private final long started=SystemClock.elapsedRealtime();
        private final Tally tally=new Tally();
        private long cpuStart, diskBytes, resourceCheckAt;
        private String device="";
        private boolean committingSummary;

        void accountImport(long bytes) {diskBytes+=bytes;} // Called under the archive's storage lock.

        Run(Context app,Config config) throws IOException,JSONException {
            this.app=app;
            this.config=config;
            archive=new PairedExperimentArchive(app);
            diskBytes=archive.occupied();
            if (diskBytes>=PairedExperimentArchive.ARCHIVE_BUDGET || archive.free()<PairedExperimentArchive.RESERVE)
                throw new IOException("Недостаточно места для архива экспериментов");
            id=archive.createId();
            snapshot=archive.create(id,config,tally);
        }

        private void perform() {
            cpuStart=SystemClock.currentThreadTimeMillis();
            int failed=0;
            String state, detail="";
            try {
                Process.setThreadPriority(Process.THREAD_PRIORITY_BACKGROUND);
                DeviceResources resources=new DeviceResources(app);
                DeviceResources.Snapshot initial=resources.read();
                device=initial.report();
                if (initial.pauseAuto()) throw new ResourceStop("Система ограничила нагрузку");
                int result=execute(config.deals,config.budget,config.cards,config.seed,config.trump,config.misere,
                    config.sampling,config.a,config.b,config.opponents,cancelled,DEADLINE_MS,raw->{
                        if (cancelled.get()) throw new Stop();
                        long now=SystemClock.elapsedRealtime();
                        if (now-resourceCheckAt>=1000) {
                            resourceCheckAt=now;
                            if (resources.read().pauseAuto()) throw new ResourceStop("Система ограничила нагрузку");
                        }
                        JSONObject deal=new JSONObject(raw);
                        if (DealArchive.integer(deal,"index")!=tally.completed)
                            throw new IOException("Исполнитель нарушил порядок раздач");
                        synchronized(PairedExperimentArchive.class) {
                            diskBytes+=archive.append(id,tally.completed,raw,diskBytes);
                        }
                        tally.add(deal,config.cards);
                        committingSummary=true;
                        checkpoint("running",0,"");
                        committingSummary=false;
                    });
                if (result==0 && tally.completed==config.deals) state="complete";
                else if (result==1) state="cancelled";
                else if (result==2) { state="deadline"; detail="Достигнут предел времени одного запуска"; }
                else throw new IOException("Исполнитель вернул неполный результат");
            } catch (Stop stop) { state="cancelled"; }
            catch (ResourceStop stop) { state="resource-stop"; detail=stop.getMessage(); }
            catch (Exception failure) {
                state="failed";
                failed=!committingSummary&&tally.completed<config.deals?1:0;
                detail=failure.getMessage();
                android.util.Log.w("PreferansLab","Paired experiment failed",failure);
            }
            try { checkpoint(state,failed,detail); }
            catch (Exception failure) {
                storageError="Итоговая запись не подтверждена. Откройте сохранённый запуск для восстановления.";
                android.util.Log.w("PreferansLab","Paired experiment checkpoint failed",failure);
            }
            finally { running=false; }
        }

        private void checkpoint(String state,int failed,String detail) throws IOException,JSONException {
            JSONObject next=new JSONObject(snapshot.toString()).put("state",state).put("message",detail==null?"":detail)
                .put("failed",failed).put("censored",config.deals-tally.completed-failed).put("summary",tally.document())
                .put("elapsedMs",SystemClock.elapsedRealtime()-started).put("cpuMs",SystemClock.currentThreadTimeMillis()-cpuStart)
                .put("device",device);
            archive.checkpoint(id,next);
            snapshot=next;
        }
    }

    private static final class Stop extends IOException {}
    private static final class ResourceStop extends IOException { ResourceStop(String message) { super(message); } }
}
