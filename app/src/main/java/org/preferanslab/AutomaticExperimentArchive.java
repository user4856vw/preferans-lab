package org.preferanslab;

import android.content.Context;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

import java.util.UUID;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** App-private, append-only outcomes. Checkpoints can lag a single published outcome. */
final class AutomaticExperimentArchive {
    static final String LEGACY_RUN_SCHEMA = "org.preferanslab.automatic-run/1";
    static final String RUN_SCHEMA = "org.preferanslab.automatic-run/2";
    static final String CHECKPOINT_SCHEMA = "org.preferanslab.automatic-checkpoint/1";
    static final String DEAL_SCHEMA = "org.preferanslab.automatic-deal/1";
    static final String PARTIAL_SCHEMA = "org.preferanslab.automatic-partial/1";
    static final String TRIAGE_SCHEMA = "org.preferanslab.automatic-triage/1";
    static final int MAX_RUNS = 256;
    static final long MAX_BYTES = 192L * 1024 * 1024;
    private static final List<String> STATES = Arrays.asList("ready","running","paused","interrupted","stopped","complete",
            "deadline","budget-exhausted","resource-stop","engine-error");
    private static final Pattern PUBLISHED_RECORD=Pattern.compile("(deal|partial)-(0|[1-9][0-9]*)\\.json(?:\\.bak)?");
    private final File root;
    private final long quota;
    private final ExperimentEngineIdentity engine;
    private long occupied;

    AutomaticExperimentArchive(Context context) {
        this(new File(context.getFilesDir(),"automatic-experiments-v1"),MAX_BYTES);
    }

    AutomaticExperimentArchive(File root,long quota) {
        this(root,quota,ExperimentEngineIdentity.current());
    }

    AutomaticExperimentArchive(File root,long quota,ExperimentEngineIdentity engine) {
        this.root = root;
        this.quota = quota;
        this.engine = engine;
    }

    static void require(boolean valid,String message) throws JSONException {
        if (!valid) throw new JSONException(message);
    }

    static String string(JSONObject object,String key) throws JSONException {
        return PairedExperimentArchive.string(object,key);
    }

    static int integer(JSONObject object,String key) throws JSONException {
        return DealArchive.integer(object,key);
    }

    static long nonnegative(JSONObject object,String key) throws JSONException {
        long value = DealArchive.integral(object.get(key));
        require(value>=0,"Недопустимое число: "+key);
        return value;
    }

    static File[] children(File dir) throws IOException {
        File[] items = dir.listFiles();
        if (items == null) throw new IOException("Недоступен каталог архива: "+dir.getName());
        return items;
    }

    private static long size(File dir) throws IOException {
        if (!dir.exists()) return 0;
        if (dir.isFile()) return dir.length();
        long bytes = 0;
        for (File child:children(dir)) bytes += size(child);
        return bytes;
    }

    private static void mkdir(File dir) throws IOException {
        if (!dir.isDirectory()&&!dir.mkdirs()&&!dir.isDirectory()) throw new IOException("Не удалось создать каталог экспериментов");
    }

    private static File backup(File file) { return new File(file.getPath()+".bak"); }

    private static boolean published(File file) { return file.isFile() || backup(file).isFile(); }

    private File directory(String id) { return new File(root,UUID.fromString(id).toString()); }
    private File identity(String id) { return new File(directory(id),"identity.json"); }
    private File checkpoint(String id) { return new File(directory(id),"checkpoint.json"); }
    private File record(String id,int index) { return new File(directory(id),"deal-"+index+".json"); }
    private File partial(String id,int attempt) { return new File(directory(id),"partial-"+attempt+".json"); }

    private static String hash(JSONObject data) { return PairedExperimentArchive.hash(data.toString()); }

    static JSONObject readSealed(File target,String... schemas) throws IOException,JSONException {
        // AtomicFile's legacy backup is the committed version. Inspect it
        // without renaming it over the base or removing staged bytes on failure.
        File legacy=backup(target);
        File committed=legacy.exists()?legacy:target;
        JSONObject data;
        try (FileInputStream input=new FileInputStream(committed)) {
            data=PortableDeal.parseDocument(PortableDeal.read(input));
        }
        String digest = string(data,"sha256");
        data.remove("sha256");
        require(Arrays.asList(schemas).contains(string(data,"schema")) && hash(data).equals(digest),"Неизвестная версия или повреждённая запись: "+target.getName());
        return data;
    }

    private void writeSealed(File target,JSONObject data,boolean newRecord) throws IOException,JSONException {
        if (newRecord && published(target)) throw new IOException("Идентификатор записи уже существует");
        JSONObject sealed = new JSONObject(data.toString()).put("sha256",hash(data));
        byte[] bytes = sealed.toString().getBytes(StandardCharsets.UTF_8);
        if (occupied + bytes.length > quota || root.getUsableSpace() < PairedExperimentArchive.RESERVE + bytes.length)
            throw new IOException("Исчерпан лимит архива или свободного места");
        long old = target.length();
        PairedExperimentArchive.write(target,bytes);
        occupied += bytes.length - old;
    }

    private List<File> runDirectories() throws IOException {
        if(!root.exists())return Collections.emptyList();
        List<File> dirs=new ArrayList<>();
        for(File child:children(root)) if(child.isDirectory()) {
            try {
                if(UUID.fromString(child.getName()).toString().equals(child.getName()))dirs.add(child);
            } catch(IllegalArgumentException ignored) { /* Foreign entries are outside this archive format. */ }
        }
        return dirs;
    }

    List<String> runs() throws IOException {
        List<File> dirs=new ArrayList<>(runDirectories());
        dirs.sort((a,b)->{
            int recent=Long.compare(b.lastModified(),a.lastModified());
            return recent==0?a.getName().compareTo(b.getName()):recent;
        });
        List<String> result=new ArrayList<>();
        for(File dir:dirs)if(published(identity(dir.getName())))result.add(dir.getName());
        return result;
    }

    private Run run(String id) throws IOException,JSONException {
        JSONObject data = readSealed(identity(id),RUN_SCHEMA,LEGACY_RUN_SCHEMA);
        require(id.equals(string(data,"id")) && string(data,"sourceRevision").length()<=64 &&
                nonnegative(data,"createdMs")>0,"Неверный манифест эксперимента");
        boolean compatible=RUN_SCHEMA.equals(string(data,"schema"))&&engine.matches(data.optJSONObject("engine"));
        return new Run(id,AutomaticExperiment.Config.read(data.getJSONObject("config")),hash(data),data,compatible);
    }

    Run create(AutomaticExperiment.Config config) throws IOException,JSONException {
        if(!engine.identified()) throw new IOException("Unidentified experiment engine");
        mkdir(root);
        occupied = size(root);
        if (runDirectories().size() >= MAX_RUNS || occupied >= quota || root.getUsableSpace() < PairedExperimentArchive.RESERVE)
            throw new IOException("Достигнут предел архива автоматических экспериментов");
        String id = UUID.randomUUID().toString();
        if (!directory(id).mkdir()) throw new IOException("Не удалось создать запуск");
        JSONObject data = new JSONObject().put("schema",RUN_SCHEMA).put("id",id)
                .put("sourceRevision",BuildConfig.SOURCE_REVISION).put("createdMs",System.currentTimeMillis())
                .put("config",config.document()).put("engine",engine.document());
        Run run = new Run(id,config,hash(data),data,true);
        run.progress = save(run,new Progress("ready",0,0,0,0,0,0,false,0,0,0,0,""));
        // The immutable identity is the publication point for a new run.
        writeSealed(identity(id),data,true);
        return run;
    }

    private Progress save(Run run,Progress progress) throws IOException,JSONException {
        requireCompatible(run);
        writeSealed(checkpoint(run.id),progress.document(run),false);
        run.progress = progress;
        return progress;
    }

    private static long reservationAt(long elapsed,long lostBudget) {
        return Math.max(0,Math.min(AutomaticExperiment.DEAL_MS,AutomaticExperiment.RUN_MS-lostBudget-elapsed));
    }

    Progress begin(Run run,Progress before,long elapsed,long cpu,String device) throws IOException,JSONException {
        if (before.active || before.next >= run.config.count || before.attempts >= AutomaticExperiment.RUN_ATTEMPT_LIMIT)
            throw new IOException("Нельзя начать следующую раздачу");
        requireResourceFloor(before.elapsed,before.cpu,elapsed,cpu);
        long reservation=reservationAt(elapsed,before.lostBudget);
        if(reservation<=0)throw new IOException("Исчерпан лимит времени");
        return save(run,new Progress("running",before.next,before.complete,before.failed,before.evaluated,
                before.attempts+1,before.next+1,true,elapsed,cpu,before.lostBudget,reservation,device));
    }

    Progress finish(Run run,Progress before,String state,long elapsed,long cpu,String device) throws IOException,JSONException {
        if (before.active) throw new IOException("Требуется исход начатой раздачи");
        requireResourceFloor(before.elapsed,before.cpu,elapsed,cpu);
        return save(run,new Progress(state,before.next,before.complete,before.failed,before.evaluated,
                before.attempts,before.started,false,elapsed,cpu,before.lostBudget,0,device));
    }

    Progress publish(Run run,Progress before,JSONObject outcome,boolean consumed,long wall,long cpu,
                     long elapsed,long totalCpu,String device) throws IOException,JSONException {
        return save(run,appendOutcome(run,before,outcome,consumed,wall,cpu,elapsed,totalCpu,device));
    }

    // Publication is the commit point. Recovery derives the next checkpoint from this record after interruption.
    Progress appendOutcome(Run run,Progress before,JSONObject outcome,boolean consumed,long wall,long cpu,
                           long elapsed,long totalCpu,String device) throws IOException,JSONException {
        requireCompatible(run);
        require(before.active,"Нет начатой раздачи");
        JSONObject data = new JSONObject().put("schema",consumed?DEAL_SCHEMA:PARTIAL_SCHEMA)
                .put("run",run.id).put("identity",run.digest).put("index",before.next).put("attempt",before.attempts)
                .put("wallMs",wall).put("cpuMs",cpu).put("elapsedMs",elapsed).put("runCpuMs",totalCpu)
                .put("device",device).put("outcome",outcome);
        Deal deal=verifiedOutcome(run,data,before.next,consumed);
        Progress next=after(run,before,deal,consumed);
        writeSealed(consumed?record(run.id,before.next):partial(run.id,before.attempts),data,true);
        return next;
    }

    private static void requireResourceFloor(long earlierWall,long earlierCpu,long elapsed,long cpu) throws JSONException {
        require(elapsed>=earlierWall && cpu>=earlierCpu,"Накопленные время и ЦП меньше подтверждённых значений");
    }

    private static Progress after(Run run,Progress before,Deal deal,boolean consumed) throws JSONException {
        deal.requireResourcesAfter(before.elapsed,before.cpu);
        int next = before.next + (consumed?1:0);
        String state = deal.complete ? next == run.config.count ? "complete" : "running" : deal.status;
        if (state.equals("deadline") && !consumed) state = "budget-exhausted";
        return new Progress(state,next,before.complete+(deal.complete?1:0),
                before.failed+(consumed&&!deal.complete?1:0),before.evaluated+deal.evaluated,
                before.attempts,before.started,false,deal.elapsed,deal.runCpu,before.lostBudget,0,deal.device);
    }

    /** Reconcile publication after a process died between record and checkpoint writes. */
    Run recover(String id) throws IOException,JSONException {
        Run run = run(id);
        return reconcile(run,run.compatible);
    }

    Run resume(String id) throws IOException,JSONException {
        Run run = run(id);
        requireCompatible(run);
        return reconcile(run,true);
    }

    private void requireCompatible(Run run) throws IOException,JSONException {
        // Recheck the archive instance's build as well as the bound run identity.
        if (!run.compatible || !engine.matches(run.identity.optJSONObject("engine")))
            throw new IOException("Experiment engine is incompatible or unidentified. Open the saved replay or start a new run.");
    }

    private Run reconcile(Run run,boolean repair) throws IOException,JSONException {
        if(repair) occupied = size(root);
        String id = run.id;
        Progress saved = Progress.read(run,readSealed(checkpoint(id),CHECKPOINT_SCHEMA));
        Set<Integer> records=new HashSet<>(), partials=new HashSet<>();
        for(File file:children(directory(id))) {
            String name=file.getName();
            if((!name.startsWith("deal-")&&!name.startsWith("partial-"))||name.endsWith(".json.new"))continue;
            Matcher matcher=PUBLISHED_RECORD.matcher(name);
            require(file.isFile()&&matcher.matches(),"Неканоническая запись журнала: "+name);
            long number;
            try { number=Long.parseLong(matcher.group(2)); }
            catch(NumberFormatException invalid) { throw new JSONException("Неверный номер записи: "+name); }
            boolean isDeal=matcher.group(1).equals("deal");
            require(isDeal?number<run.config.count:number>=1&&number<=saved.attempts,
                    "Опубликованная запись вне контрольной точки: "+name);
            // Base and legacy backup are two physical files for one committed identity.
            (isDeal?records:partials).add((int)number);
        }
        int files=records.size();
        require(files>=saved.next&&files<=saved.next+(saved.active?1:0),"Неполная последовательность опубликованных раздач");
        for(int ordinal=0;ordinal<files;ordinal++)
            require(records.contains(ordinal),"Пропущена опубликованная раздача "+ordinal);

        // Visit attempts in journal order and keep only the next committed deal in memory.
        int ordinal=0,completed=0,failed=0;
        long evaluated=0,lostBudget=0,elapsed=0,cpu=0;
        Deal next=files==0?null:deal(run,0);
        int closedAttempts=saved.attempts-(saved.active?1:0);
        for(int attempt=1;attempt<=closedAttempts;attempt++) {
            require(next==null||next.attempt>=attempt,"Повтор или пропуск номера попытки раздачи "+ordinal);
            if(next!=null&&next.attempt==attempt) {
                require(ordinal<saved.next&&!partials.contains(attempt),"Конфликт попытки и опубликованного исхода: "+attempt);
                next.requireResourcesAfter(elapsed,cpu);
                elapsed=next.elapsed;
                cpu=next.runCpu;
                if(next.complete)completed++;else failed++;
                evaluated+=next.evaluated;
                ordinal++;
                next=ordinal<files?deal(run,ordinal):null;
                continue;
            }
            require(partials.contains(attempt),"Пропущена частичная попытка "+attempt);
            JSONObject raw=readPartial(run,ordinal,attempt);
            if(raw.has("outcome")) {
                Deal outcome=verifiedOutcome(run,raw,ordinal,false);
                outcome.requireResourcesAfter(elapsed,cpu);
                elapsed=outcome.elapsed;
                cpu=outcome.runCpu;
                evaluated+=outcome.evaluated;
                continue;
            }
            // Older process-interrupted markers retain the reservation alone.
            // New markers also bind the last measured pre-attempt counters.
            boolean measured=hasInterruptionResources(raw);
            if(measured) {
                long beforeElapsed=nonnegative(raw,"elapsedMs"),beforeCpu=nonnegative(raw,"runCpuMs");
                requireResourceFloor(elapsed,cpu,beforeElapsed,beforeCpu);
                elapsed=beforeElapsed;
                cpu=beforeCpu;
            }
            long reservation=lostReservation(raw);
            long available=reservationAt(elapsed,lostBudget);
            require(measured?reservation==available:reservation<=available,"Неверный резерв времени попытки "+attempt);
            lostBudget+=reservation;
        }
        require(ordinal==saved.next&&completed==saved.complete&&failed==saved.failed&&evaluated==saved.evaluated&&
                lostBudget==saved.lostBudget,"Контрольная точка расходится с журналом раздач");
        // A later checkpoint may include elapsed overhead outside any deal.
        requireResourceFloor(elapsed,cpu,saved.elapsed,saved.cpu);
        if(saved.active) {
            if(next!=null) {
                require(next.attempt==saved.attempts&&!partials.contains(saved.attempts),"Неверная опубликованная попытка");
                saved=after(run,saved,next,true);
            } else if(partials.contains(saved.attempts)) {
                JSONObject interrupted=readPartial(run,saved.next,saved.attempts);
                if(interrupted.has("outcome")) {
                    saved=after(run,saved,verifiedOutcome(run,interrupted,saved.next,false),false);
                } else {
                    require(lostReservation(interrupted)==saved.reserved,"Неверный резерв времени прерванного процесса");
                    if(hasInterruptionResources(interrupted))
                        require(nonnegative(interrupted,"elapsedMs")==saved.elapsed&&nonnegative(interrupted,"runCpuMs")==saved.cpu,
                                "Ресурсы прерванного процесса расходятся с начатой попыткой");
                    saved=saved.lostAttempt();
                }
            } else {
                JSONObject interrupted=new JSONObject().put("schema",PARTIAL_SCHEMA).put("run",id)
                        .put("identity",run.digest).put("index",saved.next).put("attempt",saved.attempts)
                        .put("status","process-interrupted").put("evaluated",JSONObject.NULL)
                        .put("recoveredMs",System.currentTimeMillis()).put("budgetReservationMs",saved.reserved)
                        .put("elapsedMs",saved.elapsed).put("runCpuMs",saved.cpu);
                if(repair) writeSealed(partial(id,saved.attempts),interrupted,true);
                saved=saved.lostAttempt();
            }
            saved=saved.state.equals("running")?saved.interrupted():saved;
            if(repair) save(run,saved);
        } else if(saved.state.equals("running")) {
            saved=saved.interrupted();
            if(repair) save(run,saved);
        }
        run.progress=saved;
        return run;
    }

    private JSONObject readPartial(Run run,int index,int attempt) throws IOException,JSONException {
        JSONObject data=readSealed(partial(run.id,attempt),PARTIAL_SCHEMA);
        require(Deal.rawIdentity(run,data,index)&&integer(data,"attempt")==attempt,"Неверная частичная попытка "+attempt);
        return data;
    }

    List<Integer> partialAttempts(Run run) throws IOException,JSONException {
        java.util.TreeSet<Integer> attempts=new java.util.TreeSet<>();
        for(File file:children(directory(run.id))) {
            Matcher match=PUBLISHED_RECORD.matcher(file.getName());
            if(!match.matches()||!match.group(1).equals("partial"))continue;
            int attempt=Integer.parseInt(match.group(2));
            require(attempt>0&&attempt<=run.progress.attempts,"Invalid partial attempt");
            attempts.add(attempt);
        }
        return new ArrayList<>(attempts);
    }

    JSONObject attemptReport(Run run,int attempt) throws IOException,JSONException {
        require(attempt>0&&attempt<=run.progress.attempts,"Invalid attempt identity");
        JSONObject data=readSealed(partial(run.id,attempt),PARTIAL_SCHEMA);
        int index=integer(data,"index");
        require(Deal.rawIdentity(run,data,index)&&integer(data,"attempt")==attempt,"Invalid attempt record");
        if(data.has("outcome"))return ExperimentReports.attempt(run,data,verifiedOutcome(run,data,index,false).evaluated);
        lostReservation(data);
        return ExperimentReports.attempt(run,data,JSONObject.NULL);
    }

    private static boolean hasInterruptionResources(JSONObject data) throws JSONException {
        require(data.has("elapsedMs")==data.has("runCpuMs"),"Неполные ресурсы прерванной попытки");
        return data.has("elapsedMs");
    }

    private static long lostReservation(JSONObject raw) throws JSONException {
        long reservation=nonnegative(raw,"budgetReservationMs");
        require("process-interrupted".equals(string(raw,"status")) && raw.has("evaluated") &&
                raw.isNull("evaluated") && reservation>0 && reservation<=AutomaticExperiment.DEAL_MS,
                "Неверная запись о прерванном процессе");
        return reservation;
    }

    private static Deal verifiedOutcome(Run run,JSONObject data,int index,boolean consumed) throws JSONException {
        Deal result=new Deal(run,data,index,consumed);
        result.verifyReplay();
        return result;
    }

    Deal deal(Run run,int index) throws IOException,JSONException {
        return verifiedOutcome(run,readSealed(record(run.id,index),DEAL_SCHEMA),index,true);
    }

    List<String> comparisons(Run run) throws IOException {
        List<String> names=new ArrayList<>();
        for(File file:children(directory(run.id))) {
            String name=file.getName();
            if(file.isFile() && name.matches("triage-[0-9]{13}-[a-f0-9-]{36}\\.json"))names.add(name);
        }
        names.sort(Collections.reverseOrder());
        return names;
    }

    JSONObject comparison(Run run) throws IOException,JSONException {
        List<String> names=comparisons(run);
        return names.isEmpty()?null:comparison(run,names.get(0));
    }

    JSONObject comparison(Run run,String name) throws IOException,JSONException {
        require(name.matches("triage-[0-9]{13}-[a-f0-9-]{36}\\.json"),"Неверное имя анализа");
        JSONObject report=readSealed(new File(directory(run.id),name),TRIAGE_SCHEMA);
        require(run.digest.equals(string(report,"identity")),"Каталог относится к другому эксперименту");
        return report;
    }

    void qualifyComparison(Run run) throws IOException,JSONException {
        requireCompatible(run);
        occupied=size(root);
        if(comparisons(run).size()>=64)throw new IOException("Достигнут предел сохранённых углублённых расчётов");
        ensureRecordCapacity();
    }

    void ensureRecordCapacity() throws IOException {
        long available=2L*PortableDeal.MAX_BYTES;
        if(occupied>quota-available || root.getUsableSpace()<PairedExperimentArchive.RESERVE+available)
            throw new IOException("Недостаточно места для раздачи и контрольной точки");
    }

    void saveComparison(Run run,JSONObject report) throws IOException,JSONException {
        qualifyComparison(run);
        require(TRIAGE_SCHEMA.equals(string(report,"schema")) && run.digest.equals(string(report,"identity")),
                "Неверная идентичность каталога");
        File file=new File(directory(run.id),"triage-"+System.currentTimeMillis()+"-"+UUID.randomUUID()+".json");
        writeSealed(file,report,true);
    }

    static final class Run {
        final String id,digest;
        final AutomaticExperiment.Config config;
        final JSONObject identity;
        final boolean compatible;
        Progress progress;
        Run(String id,AutomaticExperiment.Config config,String digest,JSONObject identity,boolean compatible) {
            this.id=id;
            this.config=config;
            this.digest=digest;
            this.identity=identity;
            this.compatible=compatible;
        }
        boolean canResume() {
            return compatible && progress.next<config.count && progress.elapsed<AutomaticExperiment.RUN_MS-progress.lostBudget &&
                    progress.attempts<AutomaticExperiment.RUN_ATTEMPT_LIMIT &&
                    !progress.state.equals("stopped")&&!progress.state.equals("budget-exhausted");
        }
    }

    static final class Progress {
        final String state,device;
        final int next,complete,failed,attempts,started;
        final long evaluated,elapsed,cpu,lostBudget,reserved;
        final boolean active;
        Progress(String state,int next,int complete,int failed,long evaluated,int attempts,int started,boolean active,
                 long elapsed,long cpu,long lostBudget,long reserved,String device) {
            this.state=state;
            this.next=next;
            this.complete=complete;
            this.failed=failed;
            this.evaluated=evaluated;
            this.attempts=attempts;
            this.started=started;
            this.active=active;
            this.elapsed=elapsed;
            this.cpu=cpu;
            this.lostBudget=lostBudget;
            this.reserved=reserved;
            this.device=device;
        }

        JSONObject document(Run run) throws JSONException {
            return new JSONObject().put("schema",CHECKPOINT_SCHEMA).put("identity",run.digest)
                    .put("state",state).put("next",next).put("complete",complete).put("failed",failed)
                    .put("evaluated",evaluated).put("attempts",attempts).put("started",started).put("active",active)
                    .put("elapsedMs",elapsed).put("cpuMs",cpu).put("lostBudgetMs",lostBudget)
                    .put("reservedMs",reserved).put("device",device);
        }

        static Progress read(Run run,JSONObject data) throws JSONException {
            Progress p=new Progress(string(data,"state"),integer(data,"next"),integer(data,"complete"),integer(data,"failed"),
                    nonnegative(data,"evaluated"),integer(data,"attempts"),integer(data,"started"),DealArchive.flag(data,"active"),
                    nonnegative(data,"elapsedMs"),nonnegative(data,"cpuMs"),nonnegative(data,"lostBudgetMs"),
                    nonnegative(data,"reservedMs"),string(data,"device"));
            require(run.digest.equals(string(data,"identity")) && STATES.contains(p.state) && p.next>=0 &&
                    p.next<=run.config.count && p.complete>=0 && p.failed>=0 && (long)p.complete+p.failed==p.next &&
                    p.attempts>=p.next+(p.active?1:0) && p.attempts<=AutomaticExperiment.RUN_ATTEMPT_LIMIT &&
                    p.started>=p.next+(p.active?1:0) && p.started<=Math.min(p.next+1,run.config.count) &&
                    p.lostBudget<=AutomaticExperiment.RUN_MS &&
                    (p.active?p.reserved>0&&p.reserved==reservationAt(p.elapsed,p.lostBudget):p.reserved==0) &&
                    (!p.active || p.state.equals("running")&&p.next<run.config.count) &&
                    (!p.state.equals("complete") || p.next==run.config.count) && p.device.length()<4096,
                    "Повреждена контрольная точка эксперимента");
            return p;
        }

        Progress interrupted() {
            return new Progress("interrupted",next,complete,failed,evaluated,attempts,started,false,elapsed,cpu,lostBudget,0,device);
        }

        Progress lostAttempt() {
            return new Progress("interrupted",next,complete,failed,evaluated,attempts,started,false,elapsed,cpu,
                    lostBudget+reserved,0,device);
        }
    }

    static final class Deal {
        final Run run;
        final JSONObject document,outcome;
        final int index,attempt,leader,declarer,taken;
        final String status,device;
        final boolean complete;
        final long[] hands=new long[3];
        final long unused,evaluated,elapsed,runCpu,wall,cpu;
        final int[] path;
        final JSONArray decisions;

        Deal(Run run,JSONObject data,int expected,boolean consumed) throws JSONException {
            this.run=run;
            document=data;
            index=integer(data,"index");
            attempt=integer(data,"attempt");
            elapsed=nonnegative(data,"elapsedMs");
            runCpu=nonnegative(data,"runCpuMs");
            device=string(data,"device");
            wall=nonnegative(data,"wallMs");
            cpu=nonnegative(data,"cpuMs");
            require(rawIdentity(run,data,expected)&&attempt>0&&attempt<=AutomaticExperiment.RUN_ATTEMPT_LIMIT
                    && device.length()<4096 && wall<=elapsed && cpu<=runCpu,
                    "Конфликт идентичности или ресурсов раздачи");
            outcome=data.getJSONObject("outcome");
            status=string(outcome,"status");
            complete=status.equals("complete");
            require(complete || status.equals("deadline") || status.equals("engine-error") ||
                    !consumed&&Arrays.asList("paused","stopped","resource-stop").contains(status),"Неверный исход попытки");
            require(string(outcome,"diagnostic").length()<4096 && (consumed||!complete),"Неверная частичная раздача");
            leader=integer(outcome,"leader");
            declarer=integer(outcome,"declarer");
            taken=integer(outcome,"tricks");
            require(integer(outcome,"index")==index && leader==index%3 && declarer==index/3%3 &&
                    taken>=0 && taken<=run.config.cards,"Неверная ротация или результат раздачи");
            JSONArray source=outcome.getJSONArray("hands");
            require(source.length()==3,"Неверные руки раздачи");
            long assigned=0;
            for(int i=0;i<3;i++) {
                hands[i]=DealArchive.mask(source.get(i));
                require((assigned & hands[i])==0 && Long.bitCount(hands[i])==run.config.cards,"Пересечение или размер рук");
                assigned|=hands[i];
            }
            unused=TrainingScenario.DECK^assigned;
            path=DealArchive.integers(outcome.getJSONArray("path"),30);
            decisions=outcome.getJSONArray("decisions");
            require(path.length==decisions.length() && path.length<=3*run.config.cards &&
                    (!complete||path.length==3*run.config.cards),"Неполная история раздачи");
            long remaining=assigned, work=0;
            for(int n=0;n<path.length;n++) {
                int card=path[n];
                Observation step=observation(n);
                require(card>=0 && card<32 && (remaining&(1L<<card))!=0 && step.selected==card &&
                        (hands[step.actor]&step.own)==step.own && (step.own&(1L<<card))!=0,
                        "Неверный ход или наблюдение");
                remaining &= ~(1L<<card);
                work += step.denominator;
            }
            evaluated=work;
        }

        private static boolean rawIdentity(Run run,JSONObject data,int expected) throws JSONException {
            return run.digest.equals(string(data,"identity")) && run.id.equals(string(data,"run")) &&
                    integer(data,"index")==expected && expected>=0 && expected<run.config.count;
        }

        Observation observation(int step) throws JSONException {
            return new Observation(decisions.getJSONObject(step),run.config,run.config.budget,declarer);
        }

        TrainingScenario training(int step,boolean open) throws JSONException {
            require(complete && step>=0 && step<=path.length,"Не завершена раздача или нет позиции");
            int viewer=step<path.length?observation(step).actor:declarer;
            return replay(step,viewer,open);
        }

        private TrainingScenario replay(int step,int viewer,boolean open) throws JSONException {
            return TrainingScenario.experiment("automatic/"+run.id+"/"+index,"Автоматический эксперимент · раздача "+(index+1),
                    run.config.misere?5:run.config.trump,leader,declarer,viewer,Math.min(run.config.budget,128),hands,unused,
                    run.config.cards==10,path,step,null,open,
                    "Исходная линия сохранена. Открытый расчёт использует полный расклад. Историческая модель использовала только сведения действующего игрока.");
        }

        void requireResourcesAfter(long earlierWall,long earlierCpu) throws JSONException {
            requireResourceFloor(earlierWall,earlierCpu,elapsed-wall,runCpu-cpu);
        }

        void verifyReplay() throws JSONException {
            TrainingScenario root=replay(0,leader,true);
            JSONObject terminal=root.at(path,0,1,null);
            int seat=root.viewer, relativeDeclarer=(declarer-seat+3)%3;
            require(terminal.getBoolean("done")==complete && terminal.getJSONArray("tricks").getInt(relativeDeclarer)==taken,
                    "Результат не соответствует сохранённым ходам");
            long publicCards=run.config.cards==10?TrainingScenario.DECK:TrainingScenario.DECK^unused;
            long[] voids=new long[3];
            for(int n=0;n<path.length;n++) {
                Observation step=observation(n);
                JSONObject frame=root.at(Arrays.copyOf(path,n),0,1,null);
                int relative=frame.getInt("next");
                require(step.actor==(relative+seat)%3 && step.leader==(frame.getInt("leader")+seat)%3 &&
                        step.taken==frame.getJSONArray("tricks").getInt(relativeDeclarer) &&
                        step.legal==frame.getLong("legal") && step.own==frame.getJSONArray("hands").getLong(relative) &&
                        step.unseen==(publicCards&~step.own) && Arrays.equals(voids,step.excluded),
                        "Сведения игрока расходятся с исходной линией");
                for(int p=0;p<3;p++) require(step.remaining[(p+seat)%3]==frame.getJSONArray("remaining").getInt(p),
                        "Не совпала вместимость руки");
                int trickStart=n-n%3;
                require(Arrays.equals(step.table,Arrays.copyOfRange(path,trickStart,n)),"Неверная история текущей взятки");
                int playedSuit=path[n]/8, leadSuit=path[trickStart]/8;
                if(playedSuit!=leadSuit) {
                    voids[step.actor]|=255L<<(8*leadSuit);
                    if(run.config.trump!=4&&playedSuit!=run.config.trump)voids[step.actor]|=255L<<(8*run.config.trump);
                }
                publicCards&=~(1L<<path[n]);
            }
        }
    }

    static final class Observation {
        final JSONObject raw;
        final int actor,leader,taken,selected,voting,expected,denominator;
        final long own,unseen,legal,support,seed;
        final long[] excluded=new long[3];
        final int[] remaining,table;
        final String method,policy;
        final List<Move> moves=new ArrayList<>();

        Observation(JSONObject raw,AutomaticExperiment.Config cfg,int budget,int declarer) throws JSONException {
            this.raw=raw;
            actor=integer(raw,"actor");
            leader=integer(raw,"leader");
            taken=integer(raw,"taken");
            selected=integer(raw,"selected");
            voting=integer(raw,"voting");
            expected=integer(raw,"expected");
            own=DealArchive.mask(raw.get("own"));
            unseen=DealArchive.mask(raw.get("unseen"));
            legal=DealArchive.mask(raw.get("legal"));
            support=nonnegative(raw,"support");
            denominator=integer(raw,"denominator");
            seed=Long.parseUnsignedLong(string(raw,"analysisSeed"));
            method=string(raw,"method");
            policy=string(raw,"policy");
            remaining=DealArchive.integers(raw.getJSONArray("remaining"),3);
            table=DealArchive.integers(raw.getJSONArray("table"),2);
            JSONArray masks=raw.getJSONArray("excluded");
            require(masks.length()==3&&remaining.length==3,"Неверные сведения игрока");
            for(int n=0;n<3;n++) {
                excluded[n]=DealArchive.mask(masks.get(n));
                require(remaining[n]>=0 && remaining[n]<=cfg.cards,"Неверное количество карт");
            }
            long seen=own|unseen;
            for(int card:table) {
                require(card>=0 && card<32 && (seen&(1L<<card))==0,"Неверная карта во взятке");
                seen|=1L<<card;
            }
            require(actor>=0 && actor<3 && leader>=0 && leader<3 && actor==(leader+table.length)%3 &&
                    taken>=0 && taken<=cfg.cards && Long.bitCount(own)==remaining[actor] && (own&unseen)==0 &&
                    legal!=0 && (legal&own)==legal && support>0 && support<=42_678_636L &&
                    cfg.policy.equals(policy) && selected>=0 && selected<32 &&
                    (legal&(1L<<selected))!=0 && voting>=0 && voting<32 && expected>=0 && expected<32,
                    "Недопустимая позиция или оценка");
            JSONArray rows=raw.getJSONArray("moves");
            if(Long.bitCount(legal)==1) {
                require(rows.length()==0 && denominator==0 && method.equals("forced") &&
                        selected==voting && selected==expected,"Числовая оценка вынужденного хода");
                return;
            }
            require(denominator==Math.min(support,budget) && rows.length()==Long.bitCount(legal) &&
                    method.equals(support<=budget?"exhaustive":"uniform-distinct"),"Неверный знаменатель оценки");
            int last=-1,voteCard=-1,meanCard=-1,bestVotes=-1,bestMerit=Integer.MIN_VALUE,totalVotes=0;
            require(declarer>=0&&declarer<3,"Неверный разыгрывающий");
            int sign=(actor==declarer)!=cfg.misere?1:-1;
            for(int n=0;n<rows.length();n++) {
                Move move=new Move(rows.getJSONArray(n),denominator,cfg.cards);
                require(move.card>last && (legal&(1L<<move.card))!=0,"Неверный набор оценённых ходов");
                for(int t=0;t<move.histogram.length;t++)
                    require(t>=taken&&t<=taken+remaining[actor]||move.histogram[t]==0,"Взятки вне возможного диапазона");
                if(move.votes>bestVotes){bestVotes=move.votes;voteCard=move.card;}
                if(sign*move.sum>bestMerit){bestMerit=sign*move.sum;meanCard=move.card;}
                totalVotes+=move.votes;
                last=move.card;
                moves.add(move);
            }
            require(totalVotes>=denominator && voting==voteCard && expected==meanCard &&
                    selected==(PairedExperiment.VOTE.equals(policy)?voting:expected),"Неверный выбор политики");
        }

        Move move(int card) { for(Move row:moves) if(row.card==card)return row;return null; }
    }

    static final class Move {
        final int card,sum,votes,zero;
        final int[] histogram;

        Move(JSONArray row,int denominator,int cards) throws JSONException {
            require(row.length()==5,"Неверная строка оценки");
            card=Math.toIntExact(DealArchive.integral(row.get(0)));
            sum=Math.toIntExact(DealArchive.integral(row.get(1)));
            votes=Math.toIntExact(DealArchive.integral(row.get(2)));
            zero=Math.toIntExact(DealArchive.integral(row.get(3)));
            histogram=DealArchive.integers(row.getJSONArray(4),11);
            require(card>=0 && card<32 && votes>=0&&votes<=denominator && histogram.length==11 &&
                    zero==histogram[0],"Неверные голоса или гистограмма");
            long count=0,total=0;
            for(int i=0;i<histogram.length;i++) {
                count+=histogram[i];
                total+=(long)i*histogram[i];
                require(histogram[i]>=0&&(i<=cards||histogram[i]==0),"Взятки за пределами раздачи");
            }
            require(count==denominator && total==sum,"Гистограмма расходится с числителем");
        }
    }
}
