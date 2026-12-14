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
    static native int executeTracked(int deals, int budget, int cards, long seed, int trump, boolean misere,
        String sampling, String a, String b, String opponents, AtomicBoolean cancel, long limitMs, Sink sink,
        boolean independentStreams, long analysisSeed);
    interface Sink {
        void accept(String deal) throws JSONException, IOException;
        default void started(int index) throws JSONException, IOException {}
    }

    static final class Config {
        final int deals, budget, cards, trump;
        final long seed;
        final Long analysisRoot;
        final boolean misere;
        final String sampling, a, b, opponents;

        Config(int deals, int budget, int cards, long seed, int trump, boolean misere,
               String sampling, String a, String b, String opponents) {
            this(deals,budget,cards,seed,trump,misere,sampling,a,b,opponents,null);
        }

        Config(int deals, int budget, int cards, long seed, int trump, boolean misere,
               String sampling, String a, String b, String opponents, Long analysisRoot) {
            if (deals < 1 || deals > 10000 || budget < 1 || budget > 10000 || cards < 1 || cards > 10 ||
                trump < 0 || trump > 4 || (misere && trump != 4) ||
                !(UNIFORM.equals(sampling) || LEGACY.equals(sampling)) ||
                !policy(a) || !policy(b) || !policy(opponents))
                throw new IllegalArgumentException("Недопустимые параметры парного эксперимента");
            this.deals = deals;
            this.budget = budget;
            this.cards = cards;
            this.seed = seed;
            this.analysisRoot = analysisRoot;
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
                PairedExperimentArchive.string(data,"opponents"), data.has("analysisRoot") ?
                    Long.valueOf(PairedExperimentArchive.string(data,"analysisRoot")) : null);
        }

        JSONObject document() throws JSONException {
            JSONObject data=new JSONObject().put("deals",deals).put("budget",budget).put("cards",cards).put("seed",Long.toString(seed))
                .put("trump",trump).put("misere",misere).put("sampling",sampling).put("a",a).put("b",b).put("opponents",opponents)
                .put("dealProtocol",analysisRoot!=null?"separate-streams@2":
                    LEGACY.equals(sampling)?"legacy-interleaved@1":"separate-streams@1")
                .put("informationModel","synthetic-post-discard@1").put("objective","actor-signed-declarer-tricks@1");
            if (analysisRoot!=null) data.put("analysisRoot",Long.toString(analysisRoot));
            return data;
        }
    }

    static final class Tally {
        int completed, wins, ties, losses, differentLines;
        long sum, squares, worlds, forced, strategic;
        boolean knownSamples=true;

        void add(JSONObject deal, int cards) throws JSONException {
            JSONArray seats = deal.getJSONArray("seats");
            if (seats.length()!=3 || DealArchive.integer(deal,"index")!=completed)
                throw new JSONException("invalid complete paired-deal sequence");
            int total=0, w=0, t=0, l=0, diverged=0, forcedMoves=0, strategicMoves=0;
            long actualWorlds=0;
            boolean samples=knownSamples;
            for (int seat=0;seat<3;seat++) {
                JSONObject pair=seats.getJSONObject(seat);
                int delta=DealArchive.integer(pair,"delta"), first=DealArchive.integer(pair,"firstDivergence");
                if (seat!=DealArchive.integer(pair,"tested") || Math.abs((long)delta)>cards || first< -1 || first>=3*cards)
                    throw new JSONException("invalid seat outcome");
                total+=delta;
                if (delta>0) w++; else if (delta<0) l++; else t++;
                if (first>=0) diverged++;
                for(String label:new String[]{"a","b"}) {
                    JSONObject arm=pair.optJSONObject(label);
                    JSONArray decisions=arm==null?null:arm.optJSONArray("decisions");
                    if(decisions==null) {samples=false;continue;}
                    for(int i=0;i<decisions.length();i++) {
                        int n=DealArchive.integer(decisions.getJSONObject(i),"denominator");
                        if(n<0||n>10000)throw new JSONException("invalid denominator in paired deal");
                        if(n==0)forcedMoves++;else strategicMoves++;
                        actualWorlds+=n;
                    }
                }
            }
            completed++;
            wins+=w;
            ties+=t;
            losses+=l;
            sum+=total;
            squares+=(long)total*total;
            differentLines+=diverged;
            worlds+=actualWorlds;
            forced+=forcedMoves;
            strategic+=strategicMoves;
            knownSamples=samples;
        }

        private static final double Z95=1.959963984540054;
        // Two-sided 0.975 Student quantiles. The large-df expansion is
        // evaluated only beyond the tabulated range.
        private static final double[] T95={
            12.7062047361747,4.30265272969614,3.18244630528426,2.7764451051978,2.57058183563631,
            2.44691185114497,2.36462425159278,2.30600413520417,2.2621571628541,2.22813885196494,
            2.20098516008295,2.17881282966342,2.16036865646279,2.14478668791693,2.13144954555978,
            2.11990529922101,2.10981557783318,2.10092204024096,2.09302405440826,2.08596344726586,
            2.07961384472766,2.07387306790403,2.06865761041904,2.06389856162802,2.05953855275329,
            2.05552943864287,2.05183051648028,2.04840714179524,2.04522964213270,2.04227245630124};
        private static double tCritical(int df) {
            if (df<=T95.length) return T95[df-1];
            double z=Z95, z2=z*z, d=df;
            return z+z*(z2+1)/(4*d)+z*((5*z2+16)*z2+3)/(96*d*d)
                +z*(((3*z2+19)*z2+17)*z2-15)/(384*d*d*d);
        }

        JSONObject document() throws JSONException {
            Object mean=JSONObject.NULL, se=JSONObject.NULL, low=JSONObject.NULL, high=JSONObject.NULL;
            Object oldLow=JSONObject.NULL, oldHigh=JSONObject.NULL;
            if (completed>0) mean=sum/(3.0*completed);
            if (completed>1) {
                double error=Math.sqrt((completed*squares-sum*sum)/(double)completed/(completed-1)/completed)/3;
                se=error;
                double center=(double)mean, margin=tCritical(completed-1)*error;
                low=center-margin;
                high=center+margin;
                oldLow=center-Z95*error;
                oldHigh=center+Z95*error;
            }
            return new JSONObject().put("completed",completed).put("comparisons",3*completed)
                .put("wins",wins).put("ties",ties).put("losses",losses).put("differentLines",differentLines)
                .put("sumSeatDeltas",sum).put("sumSquaredDealTotals",squares)
                .put("meanSignedDelta",mean).put("clusterSE",se).put("normal95Low",oldLow).put("normal95High",oldHigh)
                .put("interval95Low",low).put("interval95High",high).put("intervalMethod","student-t-on-deal-means@2")
                .put("evaluatedWorlds",knownSamples?worlds:JSONObject.NULL)
                .put("forcedDecisions",knownSamples?forced:JSONObject.NULL)
                .put("strategicDecisions",knownSamples?strategic:JSONObject.NULL);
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
        if (current!=null && current.running || AutomaticExperiment.busy()) throw new IOException("Эксперимент уже выполняется");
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
        private int dealsStarted;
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
            try {
                performRun();
            } catch (LinkageError failure) {
                storageError="Исполнитель недоступен. Откройте сохранённый запуск для восстановления.";
                android.util.Log.w("PreferansLab","Paired experiment runtime unavailable",failure);
            } finally {
                running=false;
            }
        }

        private void performRun() {
            cpuStart=SystemClock.currentThreadTimeMillis();
            int failed=0;
            String state, detail="";
            try {
                Process.setThreadPriority(Process.THREAD_PRIORITY_BACKGROUND);
                DeviceResources resources=new DeviceResources(app);
                DeviceResources.Snapshot initial=resources.read();
                device=initial.report();
                if (initial.pauseAuto()) throw new ResourceStop("Система ограничила нагрузку");
                checkpoint("running",0,"");
                int result=executeTracked(config.deals,config.budget,config.cards,config.seed,config.trump,config.misere,
                    config.sampling,config.a,config.b,config.opponents,cancelled,DEADLINE_MS,new Sink() {
                        @Override public void started(int index) throws JSONException,IOException {
                            if (index!=dealsStarted || index!=tally.completed)
                                throw new IOException("Исполнитель нарушил порядок раздач");
                            if (cancelled.get()) throw new Stop();
                            checkResources(resources);
                            dealsStarted++;
                            checkpoint("running",0,"");
                        }

                        @Override public void accept(String raw) throws JSONException,IOException {
                            if (cancelled.get()) throw new Stop();
                            checkResources(resources);
                            JSONObject deal=new JSONObject(raw);
                            if (DealArchive.integer(deal,"index")!=tally.completed || dealsStarted!=tally.completed+1)
                                throw new IOException("Исполнитель нарушил порядок раздач");
                            // An already started atomic publication finishes before a stop takes effect.
                            synchronized(PairedExperimentArchive.class) {
                                diskBytes+=archive.append(id,tally.completed,raw,diskBytes);
                            }
                            tally.add(deal,config.cards);
                            committingSummary=true;
                            checkpoint("running",0,"");
                            committingSummary=false;
                        }
                    },config.analysisRoot!=null,config.analysisRoot==null?0:config.analysisRoot);
                if (result==0 && tally.completed==config.deals) state="complete";
                else if (result==1) state="cancelled";
                else if (result==2) { state="deadline"; detail="Достигнут предел времени одного запуска"; }
                else throw new IOException("Исполнитель вернул неполный результат");
            } catch (Stop stop) { state="cancelled"; }
            catch (ResourceStop stop) { state="resource-stop"; detail=stop.getMessage(); }
            catch (Exception failure) {
                state="failed";
                failed=!committingSummary&&tally.completed<dealsStarted?1:0;
                detail=failure.getMessage();
                android.util.Log.w("PreferansLab","Paired experiment failed",failure);
            }
            try { checkpoint(state,failed,detail); }
            catch (Exception failure) {
                storageError="Итоговая запись не подтверждена. Откройте сохранённый запуск для восстановления.";
                android.util.Log.w("PreferansLab","Paired experiment checkpoint failed",failure);
            }
        }

        private void checkResources(DeviceResources resources) throws ResourceStop {
            long now=SystemClock.elapsedRealtime();
            if (now-resourceCheckAt>=1000) {
                resourceCheckAt=now;
                if (resources.read().pauseAuto()) throw new ResourceStop("Система ограничила нагрузку");
            }
        }

        private void checkpoint(String state,int failed,String detail) throws IOException,JSONException {
            JSONObject next=new JSONObject(snapshot.toString()).put("state",state).put("message",detail==null?"":detail)
                .put("failed",failed).put("started",dealsStarted).put("requested",config.deals)
                .put("notStarted",config.deals-dealsStarted).put("censored",dealsStarted-tally.completed-failed)
                .put("summary",tally.document())
                .put("elapsedMs",SystemClock.elapsedRealtime()-started).put("cpuMs",SystemClock.currentThreadTimeMillis()-cpuStart)
                .put("device",device);
            archive.checkpoint(id,next);
            snapshot=next;
        }
    }

    private static final class Stop extends IOException {}
    private static final class ResourceStop extends IOException { ResourceStop(String message) { super(message); } }
}
