package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.Callable;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

public final class PairedExperimentsActivity extends Activity {
    private static final int EXPORT=41, IMPORT=42, PAGE=25;
    private static final String[] CONTRACTS={"Пики","Червы","Бубны","Трефы","Без козыря","Мизер"};
    private final ExecutorService io=Executors.newSingleThreadExecutor();
    private final Handler main=new Handler(Looper.getMainLooper());
    private final Runnable refresh=new Runnable(){@Override public void run(){updateProgress();main.postDelayed(this,250);}};
    private PairedExperimentArchive archive;
    private PortableStorage storage;
    private LinearLayout results;
    private ScrollView scroll;
    private EditText deals,budget,cards,seed,analysisRoot;
    private android.widget.CheckBox historicalStreams;
    private Spinner reference,candidate,opponents,contract,sampling;
    private TextView workload,progress;
    private Button start,stop;
    private JSONArray registry;
    private JSONObject displayed;
    private PairedExperiment.Run lastRun;
    private boolean watching=true, ioBusy;
    private byte[] pendingExport;
    private String pendingName;
    private PortableStorage.Format pendingFormat=PortableStorage.Format.JSON;
    private String selectedRun,selectedImport;
    private int selectedDeal=-1,selectedSeat=-1;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        requestWindowFeature(android.view.Window.FEATURE_NO_TITLE);
        archive=new PairedExperimentArchive(this);
        storage=new PortableStorage(this);
        try { registry=new JSONArray(PairedExperiment.registry()); }
        catch (JSONException invalid) { throw new IllegalStateException("Experiment policy registry unreadable",invalid); }
        scroll=LabUi.scroll(this);
        LinearLayout form=column();
        form.setPadding(dp(18),dp(16),dp(18),dp(20));
        scroll.addView(form);
        setContentView(scroll);
        heading(form,l("Парные эксперименты"));
        label(form,l("A и B по очереди играют на одной раздаче против выбранных соперников. Проверяются все три места."),15,TableActivity.MUTED);
        LinearLayout policies=panel(form);
        reference=policy(policies,l("Алгоритм A · Эталон"),0);
        candidate=policy(policies,l("Алгоритм B · Кандидат"),1);
        opponents=policy(policies,l("Алгоритм соперников"),0);
        LinearLayout inputs=panel(form);
        deals=number(inputs,l("Независимые раздачи · 1–10 000"),"10",false);
        cards=number(inputs,l("Карт на руку · 1–10"),"3",false);
        budget=number(inputs,l("Максимальное число моделируемых раскладов на ход"),"16",false);
        seed=number(inputs,l("Зерно раздач"),"2026",true);
        analysisRoot=number(inputs,l("Зерно анализа · пусто для независимой генерации"),"",true);
        historicalStreams=new android.widget.CheckBox(this);
        historicalStreams.setText(l("Исторический протокол генерации"));
        historicalStreams.setTextColor(TableActivity.IVORY);
        historicalStreams.setMinHeight(dp(48));
        historicalStreams.setOnCheckedChangeListener((control,checked)->analysisRoot.setEnabled(!checked));
        inputs.addView(historicalStreams);
        contract=spinner(inputs,l("Контракт"),LabTranslations.labels(this,CONTRACTS),4);
        sampling=spinner(inputs,l("Выборка раскладов"),new String[]{l("Равномерная без повторов"),l("Историческая с возвращением")},0);
        workload=label(form,"",15,TableActivity.GOLD);
        deals.addTextChangedListener(new TextWatcher(){
            @Override public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            @Override public void onTextChanged(CharSequence s,int start,int before,int count){workload();}
            @Override public void afterTextChanged(Editable s){}
        });
        workload();
        start=button(form,l("Запустить эксперимент"),this::startRun,true);
        stop=button(form,l("Остановить эксперимент"),()->{
            PairedExperiment.Run run=PairedExperiment.current();
            if (run!=null) run.cancelled.set(true);
            updateProgress();
        },false);
        progress=label(form,"",15,TableActivity.MUTED);
        results=column();
        form.addView(results);
        button(form,l("Сохранённые эксперименты"),this::saved,false);
        button(form,l("Импортированные пары"),this::imports,false);
        button(form,l("Загрузить парную раздачу"),()->picker(new Intent(Intent.ACTION_OPEN_DOCUMENT)
            .setType("*/*").addCategory(Intent.CATEGORY_OPENABLE),IMPORT),false);
        if (state!=null) {
            restoreControls(state);
            pendingExport=state.getByteArray("pendingExport");
            pendingName=state.getString("pendingName");
            pendingFormat=PortableStorage.Format.valueOf(state.getString("pendingFormat","JSON"));
            scroll.post(()->scroll.scrollTo(0,state.getInt("scroll")));
            String opened=state.getString("opened");
            selectedRun=state.getString("selectedRun");selectedImport=state.getString("selectedImport");
            selectedDeal=state.getInt("selectedDeal",-1);selectedSeat=state.getInt("selectedSeat",-1);
            if (opened!=null && !state.getBoolean("watching",true)) openRun(opened);
            else restoreReplay();
        }
        updateProgress();
    }

    private void workload() {
        try {
            long count=Long.parseLong(value(deals));
            if (count<1 || count>10000) throw new NumberFormatException();
            workload.setText(3*count+l(" парных сравнений · ")+6*count+l(" розыгрышей"));
        } catch (NumberFormatException invalid) { workload.setText(l("Укажите от 1 до 10 000 раздач")); }
    }

    private void startRun() {
        try {
            int mode=contract.getSelectedItemPosition();
            Long root=null;
            if (!historicalStreams.isChecked())
                root=value(analysisRoot).isEmpty()?new java.security.SecureRandom().nextLong():Long.parseLong(value(analysisRoot));
            PairedExperiment.Config config=new PairedExperiment.Config(Integer.parseInt(value(deals)),Integer.parseInt(value(budget)),
                Integer.parseInt(value(cards)),Long.parseLong(value(seed)),Math.min(4,mode),mode==5,
                sampling.getSelectedItemPosition()==0?PairedExperiment.UNIFORM:PairedExperiment.LEGACY,
                policyId(reference),policyId(candidate),policyId(opponents),root);
            PairedExperiment.start(this,config);
            watching=true;
            updateProgress();
        } catch (IllegalArgumentException | IOException | JSONException failure) { message(failure); }
    }

    private String policyId(Spinner choice) throws JSONException {
        return registry.getJSONObject(choice.getSelectedItemPosition()).getString("id");
    }

    private void updateProgress() {
        PairedExperiment.Run run=PairedExperiment.current();
        boolean active=run!=null&&run.running;
        start.setEnabled(!active);
        stop.setEnabled(active && !run.cancelled.get());
        if (run!=null && run!=lastRun) {lastRun=run;watching=true;}
        if (active) {
            int done=run.snapshot.optJSONObject("summary").optInt("completed");
            progress.setText((run.cancelled.get()?l("Остановка · "):l("Выполняется · "))+done+" / "+run.config.deals);
        } else progress.setText(run!=null && !run.storageError.isEmpty()?run.storageError:"");
        if (watching && run!=null && !active && displayed!=run.snapshot && run.storageError.isEmpty()) show(run.snapshot);
    }

    private void show(JSONObject manifest) {
        displayed=manifest;
        results.removeAllViews();
        LinearLayout pane=panel(results);
        heading(pane,l("Результат"));
        try {
            PairedExperiment.Config config=PairedExperiment.Config.read(manifest.getJSONObject("config"));
            JSONObject summary=manifest.getJSONObject("summary");
            int finished=summary.getInt("completed"), censored=manifest.getInt("censored"), failed=manifest.getInt("failed");
            String explanation=manifest.optString("message");
            label(pane,stateText(manifest.getString("state"))+(explanation.isEmpty()?"":" · "+explanation),16,TableActivity.GOLD);
            label(pane,"A · "+namedPolicy(config.a)+"\nB · "+namedPolicy(config.b)+l("\nСоперники · ")+namedPolicy(config.opponents)
                +l("\nВыборка · ")+config.sampling,14,TableActivity.IVORY);
            label(pane,l("Зерно раздач ")+config.seed+" · "+l(CONTRACTS[config.misere?5:config.trump])+l(" · карт ")+config.cards+l(" · бюджет ")+config.budget
                +l("\nЗерно анализа · ")+(config.analysisRoot==null?l("исторический протокол"):config.analysisRoot),14,TableActivity.MUTED);
            String outcomes=manifest.has("started")?
                l("Запрошено ")+config.deals+l(", начато ")+manifest.getInt("started")+l(", не начато ")+manifest.getInt("notStarted")
                +l("\nЗавершено ")+finished+l(", с ошибкой ")+failed+l(", прервано ")+censored:
                l("Запрошено ")+config.deals+l(", завершено ")+finished+l(", с ошибкой ")+failed+l(", без результата ")+censored
                +l("\nИсторическая запись без числа начатых раздач");
            label(pane,outcomes+l("\nПобеды / ничьи / поражения B · ")+summary.getInt("wins")+" / "+summary.getInt("ties")+" / "+summary.getInt("losses")
                +l("\nРазные продолжения · ")+summary.getInt("differentLines")+l(" из ")+summary.getInt("comparisons"),15,TableActivity.IVORY);
            boolean student=summary.has("interval95Low");
            String low=student?"interval95Low":"normal95Low", high=student?"interval95High":"normal95High";
            label(pane,l("Средняя разница B−A · ")+quantity(summary,"meanSignedDelta")+"\n"
                +l("Ошибка по раздачам · ")+quantity(summary,"clusterSE")+l("\n95% интервал ")+(student?l("Стьюдента"):l("(исторический)"))+" · "+
                (summary.isNull(low)?l("меньше двух полных раздач"):quantity(summary,low)+" … "+quantity(summary,high)),17,TableActivity.GOLD);
            label(pane,l("Плюс означает улучшение по цели проверяемого игрока. Результат измеряет взятки, а счёт в пуле зависит от контракта.")
                +(config.a.equals(config.b)?l("\nКонтроль A/A: ожидаются одинаковые ходы и нулевая разница."):"")
                +(finished<config.deals?l("\nЧастичный результат по завершённым раздачам. Трудные раздачи могли остаться без результата."):"")
                +l("\nВремя ")+seconds(manifest,"elapsedMs")+l(" · процессор ")+seconds(manifest,"cpuMs")+l(" · потоков 1"),14,TableActivity.MUTED);
            String id=manifest.getString("id");
            if (finished>0) button(pane,l("Просмотреть раздачи"),()->page(id,finished,0),true);
            label(pane,t("Оценено раскладов","Evaluated worlds")+" · "+available(summary,"evaluatedWorlds")
                    +" · "+t("вынужденные ходы","forced moves")+" "+available(summary,"forcedDecisions"),14,TableActivity.MUTED);
            button(pane,l("Копировать JSON отчёта"),()->copy(l("Эксперимент JSON"),manifest.toString()),false);
            button(pane,l("Копировать CSV отчёта"),()->copy(l("Эксперимент CSV"),csv(manifest)),false);
            String filename="experiment-"+id.substring(0,8);
            button(pane,l("Сохранить JSON отчёта…"),()->chooseExport(manifest,filename),false);
            button(pane,l("Сохранить CSV отчёта…"),()->task(()->csv(manifest),
                    data->chooseExport(data,filename,PortableStorage.Format.CSV)),false);
            button(pane,l("Читать и копировать отчёт"),()->{
                String report=humanReport(manifest);
                new AlertDialog.Builder(this).setTitle(t("Отчёт","Report")).setMessage(report)
                    .setPositiveButton(t("Копировать","Copy"),(d,n)->copy("Preferans Lab",report))
                    .setNeutralButton(t("Сохранить текст…","Save text…"),(d,n)->chooseExport(report,filename,PortableStorage.Format.TEXT))
                    .setNegativeButton(t("Закрыть","Close"),null).show();
            },false);
            button(pane,l("Повторить параметры"),()->apply(config),false);
            if (manifest.has("device")) button(pane,l("Условия выполнения"),()->new AlertDialog.Builder(this).setTitle(l("Условия выполнения"))
                .setMessage(manifest.optString("device")).setPositiveButton(l("Закрыть"),null).show(),false);
        } catch (JSONException | IllegalArgumentException invalid) { message(invalid); }
    }

    private static String available(JSONObject object,String key) {
        return object.isNull(key)?"—":object.optString(key);
    }

    private String humanReport(JSONObject report) {
        JSONObject c=report.optJSONObject("config"),s=report.optJSONObject("summary");
        return t("Парные эксперименты","Paired experiments")+" · "+report.optString("id")+"\n"
            +"A "+c.optString("a")+" / B "+c.optString("b")+" · "+t("соперники","opponents")+" "+c.optString("opponents")+"\n"
            +t("Выборка","Sampling")+" "+c.optString("sampling")+" · "+t("бюджет на ход","per-move budget")+" "+c.optInt("budget")+"\n"
            +stateText(report.optString("state"))+" · n="+s.optInt("completed")+"/"+c.optInt("deals")
            +" · "+t("ошибки","failed")+" "+report.optInt("failed")+" · "+t("прервано","censored")+" "+report.optInt("censored")+"\n"
            +t("Начато","Started")+" "+available(report,"started")+" · "+t("не начато","not started")+" "+available(report,"notStarted")+"\n"
            +"B−A "+quantity(s,"meanSignedDelta")+" · SE "+quantity(s,"clusterSE")+" · 95% "
            +quantity(s,"interval95Low")+" … "+quantity(s,"interval95High")+" · "+s.optString("intervalMethod")+"\n"
            +t("Победы / ничьи / поражения","Wins / ties / losses")+" "+s.optInt("wins")+"/"+s.optInt("ties")+"/"+s.optInt("losses")+"\n"
            +t("Оценено раскладов","Evaluated worlds")+" "+available(s,"evaluatedWorlds")+"\n"
            +t("Сравнение взяток по завершённым раздачам. Трудные раздачи могли остаться без результата.",
                    "Trick utility for completed deals. Difficult deals may be underrepresented.");
    }

    private String stateText(String state) {
        switch(state) {
            case "complete": return l("Завершён");
            case "cancelled": return l("Остановлен · частичный результат");
            case "deadline": return l("Истёк срок · частичный результат");
            case "resource-stop": return l("Остановка по ресурсам · частичный результат");
            case "interrupted": return l("Прерван · частичный результат");
            case "failed": return l("Ошибка · частичный результат");
            default: return l("Выполняется");
        }
    }

    private static String quantity(JSONObject summary,String key) {
        return summary.isNull(key)?"—":String.format(Locale.ROOT,"%+.4f",summary.optDouble(key));
    }

    private String seconds(JSONObject data,String key) {
        return String.format(Locale.ROOT,l("%.1f с"),data.optLong(key)/1000.0);
    }

    static String csv(JSONObject manifest) {return ExperimentReports.pairedCsv(manifest);}

    private void apply(PairedExperiment.Config config) {
        deals.setText(Integer.toString(config.deals));
        cards.setText(Integer.toString(config.cards));
        budget.setText(Integer.toString(config.budget));
        seed.setText(Long.toString(config.seed));
        analysisRoot.setText(config.analysisRoot==null?"":Long.toString(config.analysisRoot));
        historicalStreams.setChecked(config.analysisRoot==null);
        contract.setSelection(config.misere?5:config.trump);
        sampling.setSelection(PairedExperiment.LEGACY.equals(config.sampling)?1:0);
        selectPolicy(reference,config.a);
        selectPolicy(candidate,config.b);
        selectPolicy(opponents,config.opponents);
        scroll.smoothScrollTo(0,0);
    }

    private void selectPolicy(Spinner choice,String id) {
        for(int i=0;i<registry.length();i++) if(id.equals(registry.optJSONObject(i).optString("id"))) choice.setSelection(i);
    }

    private String policyLabel(JSONObject row) {
        if(!LabUi.english(this))return row.optString("label");
        return PairedExperiment.VOTE.equals(row.optString("id"))?"Voting":"Expected tricks";
    }

    private String policyHelp(JSONObject row) {
        if(!LabUi.english(this))return row.optString("description");
        return PairedExperiment.VOTE.equals(row.optString("id"))
            ?"Choose the move with the most optimal-world votes. Tied moves in one world each receive a vote."
            :"Choose the best mean declarer trick count for the acting role and contract.";
    }

    private String namedPolicy(String id) {
        for(int i=0;i<registry.length();i++) {
            JSONObject row=registry.optJSONObject(i);
            if(id.equals(row.optString("id"))) return policyLabel(row)+" · "+id;
        }
        return id;
    }

    private void saved() {
        task(()->{
            List<JSONObject> manifests=new ArrayList<>();
            for(String id:archive.runs()) {
                try { manifests.add(archive.manifest(id)); }
                catch (Exception unreadable) { manifests.add(new JSONObject().put("id",id).put("state","unreadable")); }
            }
            return manifests;
        },list->{
            String[] labels=new String[list.size()];
            for(int i=0;i<labels.length;i++) {
                JSONObject item=list.get(i), summary=item.optJSONObject("summary");
                labels[i]=item.optString("id").substring(0,8)+" · "+(summary==null?l("Запись недоступна"):
                    stateText(item.optString("state"))+l(" · раздач ")+summary.optInt("completed"));
            }
            if(labels.length==0){notice(l("Архив экспериментов пуст"));return;}
            new AlertDialog.Builder(this).setTitle(l("Сохранённые эксперименты")).setItems(labels,(d,i)->openRun(list.get(i).optString("id")))
                .setNegativeButton(l("Закрыть"),null).show();
        });
    }

    private void openRun(String id) {
        task(()->archive.manifest(id),manifest->{watching=false;show(manifest);restoreReplay();});
    }

    private void restoreReplay() {
        String run=selectedRun, imported=selectedImport;
        int deal=selectedDeal, seat=selectedSeat;
        if(imported==null&&(run==null||deal<0))return;
        task(()->imported==null?new PairedExperimentArchive.Replay(archive.deal(run,deal)):archive.readImport(imported),
                replay->{if(seat<0)showDeal(replay,imported!=null);else compare(replay,seat,imported!=null);});
    }

    private void selectReplay(PairedExperimentArchive.Replay replay,boolean external,int seat) {
        selectedRun=replay.runId;
        selectedDeal=replay.index;
        selectedImport=external?replay.digest+".json":null;
        selectedSeat=seat;
    }

    private void clearReplay() {
        selectedRun=null;selectedImport=null;selectedDeal=-1;selectedSeat=-1;
    }

    private void page(String id,int total,int offset) {
        int end=Math.min(offset+PAGE,total);
        String[] names=new String[end-offset];
        for(int i=offset;i<end;i++) names[i-offset]=l("Раздача ")+(i+1);
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(l("Раздачи · ")+(offset+1)+"–"+end+l(" из ")+total)
            .setItems(names,(d,i)->task(()->new PairedExperimentArchive.Replay(archive.deal(id,i+offset)),this::showDeal));
        dialog.setNegativeButton(offset>0?l("Предыдущие"):l("Закрыть"),(d,w)->{if(offset>0)page(id,total,offset-PAGE);});
        if(end<total) dialog.setPositiveButton(l("Следующие"),(d,w)->page(id,total,end));
        dialog.show();
    }

    private void showDeal(PairedExperimentArchive.Replay replay) {showDeal(replay,false);}

    private void showImportedDeal(PairedExperimentArchive.Replay replay) {showDeal(replay,true);}

    private void showDeal(PairedExperimentArchive.Replay replay,boolean external) {
        selectReplay(replay,external,-1);
        try {
            String[] options=new String[7];
            for(int seat=0;seat<3;seat++) {
                JSONObject pair=replay.pair(seat);
                int first=pair.getInt("firstDivergence");
                options[seat]=l("Место ")+(seat+1)+" · Δ "+String.format(Locale.ROOT,"%+d",pair.getInt("delta"))+" · "+
                    (first<0?l("одинаковый розыгрыш"):l("расхождение на ходе ")+(first+1));
            }
            options[3]=l("Сохранить обе линии в JSON…");
            options[4]=l("Копировать CSV раздачи");
            options[5]=t("Сохранить CSV раздачи…","Save deal CSV…");
            options[6]=t("Копировать JSON раздачи","Copy deal JSON");
            new AlertDialog.Builder(this).setTitle(l("Раздача ")+(replay.index+1)).setItems(options,(dialog,i)->{
                String filename="pair-"+replay.runId.substring(0,8)+"-"+(replay.index+1);
                if(i>=3)clearReplay();
                if(i==3) chooseExport(replay.document,filename);
                else if(i==4) task(()->dealCsv(replay),text->copy(l("Парная раздача CSV"),text));
                else if(i==5) task(()->dealCsv(replay),text->chooseExport(text,filename,PortableStorage.Format.CSV));
                else if(i==6) task(replay.document::toString,text->copy("Preferans Lab JSON",text));
                else compare(replay,i,external);
            }).setNegativeButton(l("Закрыть"),(d,n)->clearReplay()).setOnCancelListener(d->clearReplay()).show();
        } catch(JSONException invalid) {message(invalid);}
    }

    private void compare(PairedExperimentArchive.Replay replay,int seat,boolean external) {
        selectReplay(replay,external,seat);
        try {
            JSONObject pair=replay.pair(seat), a=pair.getJSONObject("a"), b=pair.getJSONObject("b");
            int first=pair.getInt("firstDivergence");
            StringBuilder description=new StringBuilder(l("Взятки разыгрывающего · A ")+a.getInt("tricks")+" / B "+b.getInt("tricks"));
            description.append(l("\nОткрытый разбор завершённой раздачи"));
            if (external) description.append(l("\nЧисленные оценки из импортированного файла. Пересчёт не выполнялся."));
            if(first>=0) {
                description.append(l("\nРасхождение на ходе ")).append(first+1).append("\n");
                decision(description,"A",a,first);
                decision(description,"B",b,first);
                description.append(l("\nОценки условны и относятся к информации игрока перед ходом."));
            } else description.append(l("\nОбе линии совпали."));
            new AlertDialog.Builder(this).setTitle(l("Место ")+(seat+1)).setMessage(SuitGlyph.text(description.toString()))
                .setPositiveButton(l("Открыть A"),(d,w)->openTraining(replay,seat,false))
                .setNeutralButton(l("Открыть B"),(d,w)->openTraining(replay,seat,true))
                .setNegativeButton(l("Закрыть"),(d,n)->clearReplay()).setOnCancelListener(d->clearReplay()).show();
        } catch(JSONException invalid) {message(invalid);}
    }

    private void decision(StringBuilder text,String arm,JSONObject line,int index) throws JSONException {
        JSONObject step=line.getJSONArray("decisions").getJSONObject(index);
        int card=line.getJSONArray("path").getInt(index);
        String suits="♠♥♦♣", ranks="AKQJT987";
        int denominator=step.getInt("denominator");
        text.append("\n").append(arm).append(" · ").append(ranks.charAt(card%8)).append(suits.charAt(card/8)).append(" · ").append(step.getString("policy"))
            .append(l("\nДопустимых раскладов ")).append(step.getLong("support")).append(l(" · уникальных ")).append(step.getInt("unique"))
            .append(l(" · повторов ")).append(step.getInt("duplicates")).append(l(" · знаменатель ")).append(denominator);
        JSONArray moves=step.getJSONArray("moves");
        for(int i=0;i<moves.length();i++) {
            JSONArray row=moves.getJSONArray(i);
            int c=row.getInt(0);
            text.append("\n").append(ranks.charAt(c%8)).append(suits.charAt(c/8)).append(" · ")
                .append(String.format(Locale.ROOT,"%.2f",row.getInt(1)/(double)denominator)).append(l(" взяток · "))
                .append(row.getInt(2)).append(l(" голосов"));
        }
        text.append("\n");
    }

    private void openTraining(PairedExperimentArchive.Replay replay,int seat,boolean armB) {
        clearReplay();
        task(()->replay.training(seat,armB),scenario->{
            try {TrainingSetupActivity.open(this,scenario);}
            catch(JSONException invalid){message(invalid);}
        });
    }

    private static String dealCsv(PairedExperimentArchive.Replay replay) throws JSONException {
        StringBuilder rows=new StringBuilder("schema,run_id,deal,tested,reference_tricks,candidate_tricks,signed_delta,first_divergence\n");
        for(int seat=0;seat<3;seat++) {
            JSONObject p=replay.pair(seat);
            ExperimentReports.csvRow(rows,"org.preferanslab.paired-deal-csv/1",replay.runId,replay.index+1,seat+1,
                    p.getJSONObject("a").getInt("tricks"),p.getJSONObject("b").getInt("tricks"),
                    p.getInt("delta"),p.getInt("firstDivergence")<0?null:p.getInt("firstDivergence")+1);
        }
        return rows.toString();
    }

    private void imports() {
        task(archive::imported,names->{
            if(names.isEmpty()){notice(l("Импортированных пар пока нет"));return;}
            String[] labels=names.stream().map(name->name.substring(0,12)).toArray(String[]::new);
            new AlertDialog.Builder(this).setTitle(l("Импортированные пары")).setItems(labels,(d,i)->task(()->archive.readImport(names.get(i)),this::showImportedDeal))
                .setNegativeButton(l("Закрыть"),null).show();
        });
    }

    private void chooseExport(JSONObject document,String initial) {
        task(document::toString,text->chooseExport(text,initial,PortableStorage.Format.JSON));
    }

    private void chooseExport(String document,String initial,PortableStorage.Format format) {
        byte[] bytes=ExperimentReports.utf8(document);
        if(bytes.length>PortableDeal.MAX_BYTES){notice(t("Файл слишком велик","Report exceeds the export limit"));return;}
        EditText name=new EditText(this);
        name.setSingleLine(true);
        name.setText(initial);
        name.setContentDescription(t("Имя файла","File name"));
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(t("Имя файла","File name")).setView(name).setPositiveButton(l("Выбрать папку"),null)
            .setNegativeButton(l("Отмена"),null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            try {
                pendingName=PortableStorage.filename(value(name),format);
                pendingFormat=format;
                pendingExport=bytes;
                dialog.dismiss();
                picker(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                    |Intent.FLAG_GRANT_WRITE_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION
                    |Intent.FLAG_GRANT_PREFIX_URI_PERMISSION),EXPORT);
            } catch(IOException invalid) {name.setError(invalid.getMessage());}
        });
    }

    private void picker(Intent intent,int code) {
        if(ioBusy) return;
        try {startActivityForResult(intent,code);}
        catch(android.content.ActivityNotFoundException failure){notice(l("Системный выбор файла недоступен"));}
    }

    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if(request!=EXPORT && request!=IMPORT) return;
        byte[] payload=pendingExport;
        String name=pendingName;
        PortableStorage.Format format=pendingFormat;
        pendingExport=null;
        pendingName=null;
        if(result!=RESULT_OK || data==null || data.getData()==null) return;
        Uri uri=data.getData();
        if(request==IMPORT) task(()->archive.importDeal(storage.readDocument(uri)),this::showImportedDeal);
        else if(payload!=null) task(()->{
            String destination=storage.location(uri);
            Uri published=storage.publish(uri,name,payload,format);
            return name+"\n"+destination+"\n"+published;
        },location->new AlertDialog.Builder(this).setTitle(l("Файл сохранён")).setMessage(location).setPositiveButton(l("Закрыть"),null).show());
    }

    private <T> void task(Callable<T> read,Consumer<T> deliver) {
        if(ioBusy){notice(l("Подождите завершения текущей операции"));return;}
        ioBusy=true;
        io.execute(()->{
            try {
                T value=read.call();
                main.post(()->{ioBusy=false;if(!isFinishing()&&!isDestroyed())deliver.accept(value);});
            } catch(Exception failure) {main.post(()->{ioBusy=false;if(!isFinishing()&&!isDestroyed())message(failure);});}
        });
    }

    private void copy(String type,String data) {
        ClipboardManager clipboard=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
        clipboard.setPrimaryClip(ClipData.newPlainText(type,data));
        notice(l("Скопировано"));
    }

    private void message(Exception error) {notice(error.getMessage()==null?l("Операция завершилась ошибкой"):error.getMessage());}
    private void notice(String text) {new AlertDialog.Builder(this).setMessage(text).setPositiveButton(l("Закрыть"),null).show();}

    @Override protected void onStart(){super.onStart();main.post(refresh);}
    @Override protected void onStop(){main.removeCallbacks(refresh);super.onStop();}
    @Override protected void onDestroy(){io.shutdown();super.onDestroy();}

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putStringArray("fields",new String[]{value(deals),value(cards),value(budget),value(seed),value(analysisRoot)});
        state.putBoolean("historicalStreams",historicalStreams.isChecked());
        state.putIntArray("selectors",new int[]{reference.getSelectedItemPosition(),candidate.getSelectedItemPosition(),
            opponents.getSelectedItemPosition(),contract.getSelectedItemPosition(),sampling.getSelectedItemPosition()});
        state.putBoolean("watching",watching);
        if(displayed!=null) state.putString("opened",displayed.optString("id"));
        state.putByteArray("pendingExport",pendingExport);
        state.putString("pendingName",pendingName);
        state.putString("pendingFormat",pendingFormat.name());
        state.putInt("scroll",scroll.getScrollY());
        state.putString("selectedRun",selectedRun);state.putString("selectedImport",selectedImport);
        state.putInt("selectedDeal",selectedDeal);state.putInt("selectedSeat",selectedSeat);
    }

    private void restoreControls(Bundle state) {
        String[] saved=state.getStringArray("fields");
        if(saved!=null) {
            deals.setText(saved[0]);cards.setText(saved[1]);budget.setText(saved[2]);seed.setText(saved[3]);
            if (saved.length>4) analysisRoot.setText(saved[4]);
        }
        historicalStreams.setChecked(state.getBoolean("historicalStreams"));
        int[] positions=state.getIntArray("selectors");
        if(positions!=null) {reference.setSelection(positions[0]);candidate.setSelection(positions[1]);opponents.setSelection(positions[2]);
            contract.setSelection(positions[3]);sampling.setSelection(positions[4]);}
    }

    private String t(String ru,String en){return LabUi.text(this,ru,en);}
    private String l(String ru){return LabTranslations.label(this,ru);}
    private int dp(int value){return Math.round(value*getResources().getDisplayMetrics().density);}
    private String value(EditText input){return input.getText().toString().trim();}
    private LinearLayout column(){return LabUi.column(this);}
    private LinearLayout panel(LinearLayout owner){return LabUi.panel(owner);}
    private TextView label(LinearLayout owner,String text,int size,int color){return LabUi.label(owner,text,size,color);}
    private void heading(LinearLayout owner,String text){LabUi.heading(owner,text);}
    private Button button(LinearLayout owner,String text,Runnable action,boolean strong){return LabUi.button(owner,text,action,strong);}

    private EditText number(LinearLayout root,String title,String initial,boolean signed){
        TextView caption=label(root,title,15,TableActivity.IVORY);EditText input=new EditText(this);input.setSingleLine(true);input.setText(initial);
        input.setTextColor(TableActivity.GOLD);LabUi.associate(caption,input);
        input.setInputType(InputType.TYPE_CLASS_NUMBER|(signed?InputType.TYPE_NUMBER_FLAG_SIGNED:0));root.addView(input,new LinearLayout.LayoutParams(-1,-2));return input;
    }
    private Spinner spinner(LinearLayout root,String title,String[] names,int selected){
        TextView caption=label(root,title,15,TableActivity.IVORY);
        Spinner control=new Spinner(this);control.setMinimumHeight(dp(48));LabUi.associate(caption,control);
        ArrayAdapter<String> adapter=new ArrayAdapter<String>(this,android.R.layout.simple_spinner_item,names){
            @Override public View getView(int i,View old,ViewGroup parent){
                TextView text=(TextView)super.getView(i,old,parent);LabUi.choiceText(text,true);return text;
            }
            @Override public View getDropDownView(int index,View old,android.view.ViewGroup parent) {
                TextView text=(TextView)super.getDropDownView(index,old,parent);
                LabUi.choiceText(text,false);
                return text;
            }
        };
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        control.setAdapter(adapter);control.setSelection(selected);root.addView(control,new LinearLayout.LayoutParams(-1,-2));return control;
    }
    private Spinner policy(LinearLayout root,String title,int selected){
        String[] choices=new String[registry.length()];
        for(int i=0;i<choices.length;i++){JSONObject row=registry.optJSONObject(i);choices[i]=policyLabel(row)+" · "+row.optString("id");}
        Spinner input=spinner(root,title,choices,selected);
        TextView explanation=label(root,policyHelp(registry.optJSONObject(selected)),13,TableActivity.MUTED);
        input.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            @Override public void onItemSelected(AdapterView<?> list,View view,int index,long id){explanation.setText(policyHelp(registry.optJSONObject(index)));}
            @Override public void onNothingSelected(AdapterView<?> list){}
        });
        return input;
    }
}
