package org.preferanslab;

import android.content.Context;
import android.os.Process;
import android.os.SystemClock;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.Supplier;

/** A single local worker, with the archived deal boundary as the unit of restart. */
final class AutomaticExperiment {
    static { System.loadLibrary("preferans_jni"); }

    static final String STREAM = "indexed-independent-streams@1";
    static final String MODEL = "synthetic-post-discard@1";
    static final long DEAL_MS = 20_000, RUN_MS = 30 * 60_000L;
    static final int RUN_ATTEMPT_LIMIT = 20_000;
    private static volatile Worker current;
    // Access under PairedExperiment.class so pair, batch and deep analysis have one worker slot.
    private static volatile Control deepControl;

    static native String executeDeal(int total, int index, int cards, int budget, long seed, long analysisSeed,
                                     int trump, boolean misere, String policy, Control control, long limitMs);
    static native String evaluateObservation(int actor, int leader, int declarer, int trump, boolean misere,
                                             long own, long unseen, int[] remaining, long[] excluded, int[] table,
                                             int taken, int budget, long seed, String policy, Control control, long limitMs);

    static final class Config {
        final int count, cards, budget, trump;
        final boolean misere;
        final long dealSeed, analysisSeed;
        final String policy;

        Config(int count, int cards, int budget, int trump, boolean misere, long dealSeed,
               long analysisSeed, String policy) {
            if (count < 1 || count > 10000 || cards < 1 || cards > 10 || budget < 1 || budget > 10000 ||
                trump < 0 || trump > 4 || (misere && trump != 4) ||
                !(PairedExperiment.VOTE.equals(policy) || PairedExperiment.MEAN.equals(policy)))
                throw new IllegalArgumentException("Недопустимые параметры автоматического эксперимента");
            this.count = count;
            this.cards = cards;
            this.budget = budget;
            this.trump = trump;
            this.misere = misere;
            this.dealSeed = dealSeed;
            this.analysisSeed = analysisSeed;
            this.policy = policy;
        }

        JSONObject document() throws JSONException {
            return new JSONObject().put("count",count).put("cards",cards).put("budget",budget)
                    .put("trump",trump).put("misere",misere).put("dealSeed",Long.toString(dealSeed))
                    .put("analysisSeed",Long.toString(analysisSeed)).put("policy",policy)
                    .put("streams",STREAM).put("informationModel",MODEL).put("sampling",PairedExperiment.UNIFORM)
                    .put("maxDealMs",DEAL_MS).put("maxRunMs",RUN_MS).put("maxAttempts",RUN_ATTEMPT_LIMIT);
        }

        static Config read(JSONObject data) throws JSONException {
            Config result = new Config(DealArchive.integer(data,"count"), DealArchive.integer(data,"cards"),
                    DealArchive.integer(data,"budget"), DealArchive.integer(data,"trump"), DealArchive.flag(data,"misere"),
                    Long.parseLong(PairedExperimentArchive.string(data,"dealSeed")),
                    Long.parseLong(PairedExperimentArchive.string(data,"analysisSeed")),
                    PairedExperimentArchive.string(data,"policy"));
            if (!result.document().toString().equals(data.toString())) throw new JSONException("Неизвестный протокол эксперимента");
            return result;
        }
    }

    static final class Control {
        private final AtomicInteger request = new AtomicInteger();
        private final Supplier<DeviceResources.Snapshot> resources;
        private long nextResourceCheck;
        volatile DeviceResources.Snapshot measured;
        private volatile boolean limited;

        Control(Supplier<DeviceResources.Snapshot> resources) { this.resources = resources; }

        void pause() { request.compareAndSet(0,1); }
        void stop() { request.set(2); }

        // Called on the worker thread, including at the existing recursive solver checkpoints.
        public int poll() {
            int stop = request.get();
            if (stop != 0) return stop;
            long time = SystemClock.elapsedRealtime();
            if (time >= nextResourceCheck) {
                measured = resources.get();
                limited = measured.pauseAuto();
                nextResourceCheck = time + 1000;
            }
            return limited ? 3 : 0;
        }

        String report() {
            DeviceResources.Snapshot last = measured;
            return last == null ? "" : last.report();
        }

        String status() {
            switch (poll()) {
                case 1: return "paused";
                case 2: return "stopped";
                case 3: return "resource-stop";
                default: return "running";
            }
        }
    }

    static Worker current() { return current; }

    static boolean busy() {
        return deepControl != null || current != null && current.running;
    }

    static Control activeDeep() { return deepControl; }

    static void reserveDeep(Control control) throws IOException {
        synchronized (PairedExperiment.class) {
            ensureFree();
            deepControl = control;
        }
    }

    static void releaseDeep() {
        synchronized (PairedExperiment.class) { deepControl = null; }
    }

    private static void ensureFree() throws IOException {
        PairedExperiment.Run pair = PairedExperiment.current();
        if (busy() || pair != null && pair.running) throw new IOException("Исследовательский расчёт уже выполняется");
    }

    static Worker open(Context context, Config config, String resume) throws IOException, JSONException {
        synchronized (PairedExperiment.class) {
            ensureFree();
            Context app = context.getApplicationContext();
            AutomaticExperimentArchive archive = new AutomaticExperimentArchive(app);
            AutomaticExperimentArchive.Run run = resume == null ? archive.create(config) : archive.recover(resume);
            if (!run.canResume()) throw new IOException("Запуск завершён или исчерпал лимит");
            Worker worker = new Worker(archive,run,new Control(new DeviceResources(app)::read));
            current = worker;
            new Thread(worker::perform,"automatic-experiment").start();
            return worker;
        }
    }

    static final class Worker {
        final AutomaticExperimentArchive archive;
        final AutomaticExperimentArchive.Run run;
        final Control control;
        volatile AutomaticExperimentArchive.Progress progress;
        volatile boolean running = true;
        volatile String storageError = "";

        Worker(AutomaticExperimentArchive archive, AutomaticExperimentArchive.Run run, Control control) {
            this.archive = archive;
            this.run = run;
            this.control = control;
            progress = run.progress;
        }

        void perform() {
            try {
                Process.setThreadPriority(Process.THREAD_PRIORITY_BACKGROUND);
                loop();
            } catch (IOException | JSONException | RuntimeException | LinkageError failure) {
                storageError = "Запись не подтверждена. Откройте архив для восстановления. " + failure.getMessage();
                android.util.Log.w("PreferansLab","Automatic experiment failed",failure);
            } finally {
                running = false;
            }
        }

        private void loop() throws IOException, JSONException {
            long wallStart = SystemClock.elapsedRealtime(), cpuStart = SystemClock.currentThreadTimeMillis();
            AutomaticExperimentArchive.Progress previous = progress;
            Config config = run.config;
            while (progress.next < config.count) {
                long elapsed = previous.elapsed + SystemClock.elapsedRealtime() - wallStart;
                long cpu = previous.cpu + SystemClock.currentThreadTimeMillis() - cpuStart;
                String status = control.status();
                if (elapsed >= RUN_MS-progress.lostBudget || progress.attempts >= RUN_ATTEMPT_LIMIT) status = "budget-exhausted";
                if (!status.equals("running")) {
                    progress = archive.finish(run,progress,status,elapsed,cpu,control.report());
                    return;
                }
                archive.ensureRecordCapacity();
                progress = archive.begin(run,progress,elapsed,cpu,control.report());
                long start = SystemClock.elapsedRealtime(), startCpu = SystemClock.currentThreadTimeMillis();
                long limit = progress.reserved;
                String raw = executeDeal(config.count,progress.next,config.cards,config.budget,
                        config.dealSeed,config.analysisSeed,config.trump,config.misere,config.policy,control,limit);
                long dealWall = SystemClock.elapsedRealtime() - start, dealCpu = SystemClock.currentThreadTimeMillis() - startCpu;
                elapsed = previous.elapsed + SystemClock.elapsedRealtime() - wallStart;
                cpu = previous.cpu + SystemClock.currentThreadTimeMillis() - cpuStart;
                if (raw == null) throw new IOException("Исполнитель не подтвердил результат");
                JSONObject outcome = new JSONObject(raw);
                status = PairedExperimentArchive.string(outcome,"status");
                boolean consumed = status.equals("complete") || status.equals("engine-error") ||
                        status.equals("deadline") && limit == DEAL_MS;
                progress = archive.publish(run,progress,outcome,consumed,dealWall,dealCpu,elapsed,cpu,control.report());
                if (!status.equals("complete")) return;
            }
        }
    }
}
