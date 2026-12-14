package org.preferanslab;

import android.content.Context;
import android.util.AtomicFile;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;
import java.util.UUID;

/** Experimental records are app-private and separate from session recovery and accounting. */
final class PairedExperimentArchive {
    static final String RUN_SCHEMA="org.preferanslab.paired-run/1", DEAL_SCHEMA="org.preferanslab.paired-deal/1";
    static final long ARCHIVE_BUDGET=256L*1024*1024, RESERVE=16L*1024*1024;
    private final File root;

    PairedExperimentArchive(Context context) {
        root=new File(context.getFilesDir(),"paired-experiments-v1");
    }

    static String string(JSONObject data,String key) throws JSONException {
        Object value=data.get(key);
        if (!(value instanceof String)) throw new JSONException("invalid string: "+key);
        return (String)value;
    }

    private static void require(boolean valid,String message) throws JSONException {
        if (!valid) throw new JSONException(message);
    }

    private static void directory(File path) throws IOException {
        if (!path.isDirectory()&&!path.mkdirs()&&!path.isDirectory()) throw new IOException("Не удалось создать архив эксперимента");
    }

    private File run(String id) { return new File(root,UUID.fromString(id).toString()); }
    private File record(String id,int index) { return new File(run(id),"deal-"+index+".json"); }
    private File header(String id) { return new File(run(id),"manifest.json"); }
    private File imports() { return new File(root,"imports"); }

    long free() { return root.getParentFile().getUsableSpace(); }
    long occupied() { return occupied(root); }
    private static long occupied(File path) {
        if (path.isFile()) return path.length();
        long bytes=0;
        File[] children=path.listFiles();
        if (children!=null) for (File child:children) bytes+=occupied(child);
        return bytes;
    }

    String createId() throws IOException {
        directory(root);
        String id=UUID.randomUUID().toString();
        if (!run(id).mkdir()) throw new IOException("Не удалось создать запись запуска");
        return id;
    }

    JSONObject create(String id,PairedExperiment.Config config,PairedExperiment.Tally tally) throws JSONException,IOException {
        JSONObject data=new JSONObject().put("schema",RUN_SCHEMA).put("id",id).put("sourceRevision",BuildConfig.SOURCE_REVISION)
            .put("createdMs",System.currentTimeMillis()).put("state","running").put("config",config.document())
            .put("summary",tally.document()).put("failed",0).put("censored",config.deals)
            .put("elapsedMs",0).put("cpuMs",0).put("workers",1).put("message","");
        checkpoint(id,data);
        return data;
    }

    void checkpoint(String id,JSONObject manifest) throws IOException {
        synchronized(PairedExperimentArchive.class) {
            write(header(id),manifest.toString().getBytes(StandardCharsets.UTF_8));
        }
    }

    long append(String id,int ordinal,String payload,long used) throws IOException {
        synchronized(PairedExperimentArchive.class) {
            try {
                JSONObject manifest=read(header(id));
                File target=record(id,ordinal);
                if (exists(target)) throw new IOException("Запись раздачи уже существует");
                require("running".equals(string(manifest,"state")) && id.equals(string(manifest,"id"))
                    && ordinal>=0 && (ordinal==0 || exists(record(id,ordinal-1))),"invalid deal sequence");
                Replay incoming=new Replay(capsule(manifest,new JSONObject(payload)));
                require(incoming.index==ordinal,"invalid deal identity");
                byte[] bytes=incoming.document.toString().getBytes(StandardCharsets.UTF_8);
                if (used+bytes.length>ARCHIVE_BUDGET || free()<RESERVE+bytes.length)
                    throw new IOException("Достигнут предел места для архива экспериментов");
                write(target,bytes);
                return bytes.length;
            } catch (JSONException | IllegalArgumentException invalid) {
                throw new IOException("Неполная или повреждённая запись раздачи",invalid);
            }
        }
    }

    private static boolean exists(File target) {
        return target.exists() || new File(target.getPath()+".bak").exists();
    }

    List<String> runs() {
        List<String> ids=new ArrayList<>();
        File[] files=root.listFiles(File::isDirectory);
        if (files==null) return ids;
        Arrays.sort(files,Comparator.comparingLong(File::lastModified).reversed().thenComparing(File::getName));
        for (File folder:files) {
            if (!folder.getName().matches("[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}")) continue;
            if (exists(new File(folder,"manifest.json")) || exists(new File(folder,"deal-0.json"))) ids.add(folder.getName());
        }
        return ids;
    }

    private JSONObject orphanHeader(String id) throws IOException,JSONException {
        // Only a committed capsule carries enough run identity to recover a missing header.
        Replay first=new Replay(read(record(id,0)));
        require(first.index==0 && id.equals(first.runId),"invalid orphan experiment");
        return new JSONObject().put("schema",RUN_SCHEMA).put("id",id)
            .put("sourceRevision",string(first.document,"sourceRevision")).put("config",first.config.document())
            .put("createdMs",JSONObject.NULL).put("state","running").put("summary",new PairedExperiment.Tally().document())
            .put("failed",0).put("censored",first.config.deals).put("elapsedMs",0).put("cpuMs",0).put("workers",1);
    }

    private Replay storedRecord(String id,int index,JSONObject run) throws IOException,JSONException {
        JSONObject data=read(record(id,index));
        // Historical records contained the raw deal. Their header supplied the run identity.
        Replay replay=new Replay(data.has("schema")?data:capsule(run,data));
        require(replay.index==index && id.equals(replay.runId)
            && string(replay.document,"sourceRevision").equals(string(run,"sourceRevision"))
            && replay.config.document().toString().equals(run.getJSONObject("config").toString()),"conflicting deal identity");
        return replay;
    }

    JSONObject manifest(String id) throws IOException,JSONException {
        synchronized(PairedExperimentArchive.class) {
            PairedExperiment.Run active=PairedExperiment.current();
            if (active!=null && active.running && active.id.equals(id)) return active.snapshot;
            JSONObject data=exists(header(id))?read(header(id)):orphanHeader(id);
            require(RUN_SCHEMA.equals(string(data,"schema")) && id.equals(string(data,"id")),"invalid run identity");
            PairedExperiment.Config config=PairedExperiment.Config.read(data.getJSONObject("config"));
            PairedExperiment.Tally previous=PairedExperiment.Tally.read(data.getJSONObject("summary"));
            int failed=DealArchive.integer(data,"failed"), censored=DealArchive.integer(data,"censored");
            String state=string(data,"state");
            require(Arrays.asList("running","interrupted","complete","failed","cancelled","deadline","resource-stop").contains(state),
                "unsupported experiment state");
            boolean tracked=data.has("started");
            int started=tracked?DealArchive.integer(data,"started"):config.deals;
            int notStarted=tracked?DealArchive.integer(data,"notStarted"):0;
            require(failed>=0 && failed<=1 && censored>=0 && started>=0 && notStarted>=0
                && previous.completed+failed+censored==started && (long)started+notStarted==config.deals
                && (!tracked || DealArchive.integer(data,"requested")==config.deals),"invalid run outcomes");
            String[] names=run(id).list();
            if (names==null) throw new IOException("Не удалось прочитать архив эксперимента");
            java.util.TreeSet<Integer> indices=new java.util.TreeSet<>();
            for (String name:names) {
                if (!name.matches("deal-[0-9]+\\.json(\\.bak)?")) continue;
                int index=Integer.parseInt(name.substring(5,name.indexOf('.')));
                require(index<config.deals && name.startsWith("deal-"+index+".json"),"invalid stored deal name");
                indices.add(index);
            }
            PairedExperiment.Tally tally=new PairedExperiment.Tally();
            for (int index:indices) {
                require(index==tally.completed,"missing committed deal");
                tally.add(storedRecord(id,index,data).deal,config.cards);
            }
            require(tally.completed>=previous.completed,"missing committed deal");
            boolean interrupted="running".equals(state)||tally.completed>previous.completed;
            if (interrupted) {
                require(tally.completed<=started,"committed deal was never started");
                data.put("summary",tally.document()).put("state","interrupted").put("failed",0)
                    .put("censored",started-tally.completed).put("message","Прервано завершением процесса");
                checkpoint(id,data);
            } else {
                require(tally.completed==previous.completed && tally.sum==previous.sum && tally.squares==previous.squares
                    && tally.wins==previous.wins && tally.ties==previous.ties && tally.losses==previous.losses
                    && tally.differentLines==previous.differentLines && (!"complete".equals(state)||tally.completed==config.deals),
                    "summary does not match committed deals");
                data.put("summary",tally.document()); // Values shown come from raw records, including after inspection.
            }
            return data;
        }
    }

    JSONObject deal(String id,int index) throws IOException,JSONException {
        synchronized(PairedExperimentArchive.class) {
            JSONObject data=exists(header(id))?read(header(id)):manifest(id);
            require(index>=0 && index<DealArchive.integer(data.getJSONObject("summary"),"completed"),"uncommitted experiment deal");
            return storedRecord(id,index,data).document;
        }
    }

    List<String> imported() {
        String[] names=imports().list((dir,name)->name.matches("[0-9a-f]{64}\\.json"));
        if (names==null) return new ArrayList<>();
        Arrays.sort(names);
        return Arrays.asList(names);
    }

    Replay readImport(String name) throws IOException,JSONException {
        require(name.matches("[0-9a-f]{64}\\.json"),"invalid import name");
        Replay replay=new Replay(read(new File(imports(),name)));
        require(name.equals(replay.digest+".json"),"conflicting import identity");
        return replay;
    }

    Replay importDeal(JSONObject document) throws IOException,JSONException {
        Replay replay=new Replay(document);
        byte[] bytes=document.toString().getBytes(StandardCharsets.UTF_8);
        synchronized(PairedExperimentArchive.class) {
            directory(imports());
            File file=new File(imports(),replay.digest+".json");
            if (!file.exists()) {
                if (occupied()+bytes.length>ARCHIVE_BUDGET || free()<RESERVE+bytes.length)
                    throw new IOException("Недостаточно места для импорта");
                write(file,bytes);
                PairedExperiment.Run active=PairedExperiment.current();
                if (active!=null && active.running) active.accountImport(bytes.length);
            } else {
                return readImport(file.getName());
            }
        }
        return replay;
    }

    private static JSONObject capsule(JSONObject manifest,JSONObject deal) throws JSONException {
        JSONObject payload=new JSONObject().put("schema",DEAL_SCHEMA).put("runId",manifest.getString("id"))
            .put("sourceRevision",manifest.getString("sourceRevision")).put("config",manifest.getJSONObject("config"))
            .put("deal",deal);
        return payload.put("sha256",hash(payload.toString()));
    }

    private static String hash(String content) {
        try {
            byte[] digest=MessageDigest.getInstance("SHA-256").digest(content.getBytes(StandardCharsets.UTF_8));
            StringBuilder output=new StringBuilder();
            for (byte value:digest) output.append(String.format(Locale.ROOT,"%02x",value&255));
            return output.toString();
        } catch (NoSuchAlgorithmException unavailable) { throw new IllegalStateException(unavailable); }
    }

    private static void write(File target, byte[] bytes) throws IOException {
        if (bytes.length>PortableDeal.MAX_BYTES) throw new IOException("Экспериментальная запись слишком велика");
        AtomicFile file=new AtomicFile(target);
        FileOutputStream stream=file.startWrite();
        try {
            stream.write(bytes);
            stream.getFD().sync();
            file.finishWrite(stream);
        }
        catch (IOException | RuntimeException error) { file.failWrite(stream);throw error; }
        try (java.io.InputStream input=file.openRead()) {
            if (!Arrays.equals(bytes,PortableDeal.read(input))) throw new IOException("Запись эксперимента не подтверждена");
        }
    }

    private static JSONObject read(File file) throws IOException,JSONException {
        try (java.io.InputStream input=new AtomicFile(file).openRead()) {
            return PortableDeal.parseDocument(PortableDeal.read(input));
        }
    }

    static final class Replay {
        final JSONObject document, deal;
        final PairedExperiment.Config config;
        final String runId, digest;
        final int index, leader, declarer;
        final long[] hands=new long[3];
        final long unused;

        Replay(JSONObject original) throws JSONException {
            document=new JSONObject(original.toString());
            digest=string(document,"sha256");
            JSONObject payload=new JSONObject(document.toString());
            payload.remove("sha256");
            require(DEAL_SCHEMA.equals(string(document,"schema")) && digest.equals(hash(payload.toString())),"invalid paired document digest");
            runId=string(document,"runId");
            require(runId.equals(UUID.fromString(runId).toString()) && string(document,"sourceRevision").length()<=64,"invalid paired document identity");
            config=PairedExperiment.Config.read(document.getJSONObject("config"));
            require(config.document().toString().equals(document.getJSONObject("config").toString()),"unsupported paired protocol");
            deal=document.getJSONObject("deal");
            index=DealArchive.integer(deal,"index");
            leader=DealArchive.integer(deal,"leader");
            declarer=DealArchive.integer(deal,"declarer");
            require(index>=0&&index<config.deals&&leader==index%3&&declarer==index/3%3,"invalid experiment rotation");
            JSONArray cards=deal.getJSONArray("hands");
            require(cards.length()==3,"invalid experiment hands");
            long assigned=0;
            for (int i=0;i<3;i++) {
                hands[i]=DealArchive.mask(cards.get(i));
                require(Long.bitCount(hands[i])==config.cards&&(hands[i]&assigned)==0,"duplicate or missing experiment cards");
                assigned|=hands[i];
            }
            unused=TrainingScenario.DECK^assigned;
            require(deal.getJSONArray("seats").length()==3,"incomplete paired record");
            for (int seat=0;seat<3;seat++) {
                JSONObject pair=pair(seat), a=pair.getJSONObject("a"), b=pair.getJSONObject("b");
                require(DealArchive.integer(pair,"tested")==seat,"wrong tested seat");
                int[] pathA=path(a), pathB=path(b);
                int first=-1;
                for(int i=0;i<pathA.length;i++) if (pathA[i]!=pathB[i]) {first=i;break;}
                require(first==DealArchive.integer(pair,"firstDivergence"),"wrong first divergence");
                TrainingScenario root=training(seat,false);
                validateArm(root,seat,a,pathA,config.a,string(pair,"stream"));
                validateArm(root,seat,b,pathB,config.b,string(pair,"stream"));
                JSONArray stepsA=a.getJSONArray("decisions"), stepsB=b.getJSONArray("decisions");
                for (int step=0;step<pathA.length;step++) require(
                    string(stepsA.getJSONObject(step),"analysisSeed").equals(string(stepsB.getJSONObject(step),"analysisSeed")),
                    "unmatched paired analysis seeds");
                int sign=(seat==declarer)!=config.misere?1:-1;
                require(sign*(DealArchive.integer(b,"tricks")-DealArchive.integer(a,"tricks"))==DealArchive.integer(pair,"delta"),"wrong signed outcome");
            }
        }

        JSONObject pair(int seat) throws JSONException { return deal.getJSONArray("seats").getJSONObject(seat); }

        TrainingScenario training(int seat, boolean armB) throws JSONException {
            JSONObject pair=pair(seat);
            int[] primary=path(pair.getJSONObject(armB?"b":"a")), alternative=path(pair.getJSONObject(armB?"a":"b"));
            int first=DealArchive.integer(pair,"firstDivergence");
            require(first>=-1&&first<primary.length,"invalid experiment cursor");
            JSONObject root=TrainingScenario.empty("experiment",runId+"/"+index+"/"+seat,
                "Парный эксперимент · раздача "+(index+1)+" · "+(armB?"B":"A"), config.misere?5:config.trump,
                0,0,leader,declarer,seat,8,true).put("hands",new JSONArray(hands)).put("hindsight",true)
                .put(config.cards==10?"discard":"out",unused).put("recorded",new JSONArray(primary))
                .put("cursor",new JSONArray(Arrays.copyOf(primary,Math.max(0,first))))
                .put("note","Сохранённое продолжение эксперимента. Открытый расчёт и исторические оценки по сведениям игрока используют разные условия.");
            if (first>=0) root.put("lines",new JSONArray().put(new JSONArray(alternative)));
            return TrainingScenario.validate(root);
        }

        private int[] path(JSONObject arm) throws JSONException {
            int[] cards=DealArchive.integers(arm.getJSONArray("path"),30);
            require(cards.length==3*config.cards,"incomplete experiment path");
            return cards;
        }

        private void validateArm(TrainingScenario root,int seat,JSONObject arm,int[] path,String tested,String seed) throws JSONException {
            Long.parseUnsignedLong(seed);
            JSONObject terminal=root.at(path,0,1,null);
            require(terminal.getBoolean("done") && terminal.getJSONArray("tricks").getInt((declarer-seat+3)%3)==DealArchive.integer(arm,"tricks"),"incorrect experiment replay outcome");
            JSONArray decisions=arm.getJSONArray("decisions");
            require(decisions.length()==path.length,"incomplete decision provenance");
            for (int i=0;i<path.length;i++) {
                JSONObject step=decisions.getJSONObject(i);
                JSONObject view=root.at(Arrays.copyOf(path,i),0,1,null);
                int actor=(view.getInt("next")+seat)%3;
                String policy=actor==seat?tested:config.opponents;
                require(DealArchive.integer(step,"actor")==actor && policy.equals(string(step,"policy")),"wrong decision role or policy");
                Long.parseUnsignedLong(string(step,"analysisSeed"));
                int taken=view.getJSONArray("tricks").getInt((declarer-seat+3)%3);
                validateEstimates(step,view.getLong("legal"),path[i],actor,policy,taken,config.cards-i/3);
            }
        }

        private void validateEstimates(JSONObject step,long legal,int played,int actor,String policy,int taken,int remaining) throws JSONException {
            long support=DealArchive.integral(step.get("support"));
            int unique=DealArchive.integer(step,"unique"), denominator=DealArchive.integer(step,"denominator");
            int duplicates=DealArchive.integer(step,"duplicates");
            String method=string(step,"method");
            JSONArray moves=step.getJSONArray("moves");
            require(support>0 && support<=42_678_636L && unique>=0 && unique<=support && denominator>=unique && duplicates==denominator-unique
                && (legal&(1L<<played))!=0,"invalid sampling support");
            if (Long.bitCount(legal)==1) {
                require("forced".equals(method)&&unique==0&&denominator==0&&moves.length()==0,"invalid forced decision");
                return;
            }
            boolean legacy=PairedExperiment.LEGACY.equals(config.sampling);
            require((legacy?"legacy-replacement":support<=config.budget?"exhaustive":"uniform-distinct").equals(method)
                && denominator==(legacy?config.budget:Math.min(config.budget,support)) && unique>0 && unique<=denominator
                && (legacy||unique==denominator) && moves.length()==Long.bitCount(legal),"invalid budget denominator");
            boolean maximize=(actor==declarer)!=config.misere;
            int previous=-1, best=-1, bestValue=Integer.MIN_VALUE, votes=0;
            for (int i=0;i<moves.length();i++) {
                int[] m=DealArchive.integers(moves.getJSONArray(i),4);
                require(m.length==4&&m[0]>previous&&m[0]<32&&(legal&(1L<<m[0]))!=0
                    &&m[2]>=0&&m[2]<=denominator&&m[3]>=0&&m[3]<=denominator
                    &&(taken==0||m[3]==0)&&m[1]>=Math.max(taken*denominator,denominator-m[3])
                    &&m[1]<=(taken+remaining)*(denominator-m[3]),"invalid move estimate");
                votes+=m[2];
                int merit=PairedExperiment.VOTE.equals(policy)?m[2]:maximize?m[1]:-m[1];
                if (merit>bestValue) { bestValue=merit;best=m[0]; }
                previous=m[0];
            }
            require(votes>=denominator && best==played,"recorded votes disagree with policy decision");
        }
    }
}
