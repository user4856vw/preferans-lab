package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.view.View;
import android.view.ViewGroup;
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
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.EnumSet;
import java.util.List;
import java.util.concurrent.Callable;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

/** WP8–WP9 research UI. All exact replay and variations use the common training table. */
public final class AutomaticExperimentsActivity extends Activity {
    private static final int EXPORT=41, PAGE=20;
    private static final String[] CONTRACTS={"Пики","Червы","Бубны","Трефы","Без козыря","Мизер"};
    private final ExecutorService io=Executors.newSingleThreadExecutor();
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final Runnable tick=new Runnable() {
        @Override public void run(){ renderProgress(); ui.postDelayed(this,250); }
    };
    private AutomaticExperimentArchive archive;
    private EditText count,cards,budget,seed,analysisSeed;
    private Spinner policy,contract;
    private TextView progress;
    private LinearLayout details;
    private ScrollView scroll;
    private Button start,pause,stop,cancelDeep;
    private JSONArray policies;
    private AutomaticExperimentArchive.Run selected;
    private DealTriage.Settings settings=DealTriage.Settings.defaults();
    private String selectedId,exportName;
    private byte[] exportBytes;
    private PortableStorage.Format exportFormat=PortableStorage.Format.JSON;
    private int selectedDeal=-1,selectedStep=-1,selectedSubject=-1;
    private String selectedReason;
    private boolean loading;
    private AutomaticExperiment.Worker shownCompletion;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        archive=new AutomaticExperimentArchive(this);
        try {
            String saved=getSharedPreferences("triage_settings_v1",MODE_PRIVATE).getString("settings",null);
            if(saved!=null)settings=DealTriage.Settings.read(new JSONObject(saved));
        } catch(JSONException|IllegalArgumentException invalid) {
            android.util.Log.w("PreferansLab","Triage settings retained but could not be read");
        }
        scroll=LabUi.scroll(this);
        LinearLayout root=column();
        root.setPadding(dp(16),dp(14),dp(16),dp(26));
        scroll.addView(root);
        setContentView(scroll);
        heading(root,l("Автоматические эксперименты"));
        LinearLayout form=panel(root);
        try {
            policies=new JSONArray(PairedExperiment.registry());
            String[] labels=new String[policies.length()];
            for(int i=0;i<labels.length;i++) {
                JSONObject row=policies.getJSONObject(i);
                String id=row.getString("id");
                labels[i]=(LabUi.english(this)?(id.equals(PairedExperiment.VOTE)?"Voting":"Expected tricks"):row.getString("label"))+" · "+id;
            }
            policy=choose(form,l("Политика всех трёх игроков"),labels,0);
        } catch(JSONException|LinkageError failure) {
            label(form,l("Реестр политик недоступен."));
            return;
        }
        contract=choose(form,l("Вид игры"),LabTranslations.labels(this,CONTRACTS),4);
        label(form,l("Старт после сноса. Торговля, вист и распасы недоступны для этих экспериментов."));
        count=number(form,l("Количество раздач (1–10000)"),"10",false);
        cards=number(form,l("Карт на руке (1–10)"),"4",false);
        budget=number(form,l("Максимум моделируемых раскладов на ход"),"64",false);
        SecureRandom random=new SecureRandom();
        seed=number(form,l("Зерно раздач"),Long.toString(random.nextLong()),true);
        analysisSeed=number(form,l("Независимое зерно моделирования"),Long.toString(random.nextLong()),true);
        label(form,l("Выборка без повторов. Один фоновый поток. При паузе текущая раздача начнётся заново по сохранённому зерну."));
        start=button(form,l("Начать эксперимент"),this::startRun,true);
        pause=button(form,l("Пауза"),()->{AutomaticExperiment.Worker w=AutomaticExperiment.current();if(w!=null&&w.running)w.control.pause();},false);
        stop=button(form,l("Остановить"),()->new AlertDialog.Builder(this).setTitle(l("Остановить запуск?"))
                .setMessage(l("Готовые раздачи сохранятся. Остановленный запуск нельзя продолжить."))
                .setNegativeButton(l("Отмена"),null).setPositiveButton(l("Остановить"),(d,w)->{
                    AutomaticExperiment.Worker active=AutomaticExperiment.current();
                    if(active!=null&&active.running)active.control.stop();
                }).show(),false);
        progress=label(form,"");
        button(form,l("Архив запусков"),this::runs,false);
        cancelDeep=button(form,l("Прервать углублённый анализ"),()->{
            AutomaticExperiment.Control c=AutomaticExperiment.activeDeep();if(c!=null)c.stop();
        },false);
        details=column();
        root.addView(details);
        if(state!=null) {
            count.setText(state.getString("count","10"));cards.setText(state.getString("cards","4"));
            budget.setText(state.getString("budget","64"));seed.setText(state.getString("seed",value(seed)));
            analysisSeed.setText(state.getString("analysis",value(analysisSeed)));
            contract.setSelection(state.getInt("contract",4));policy.setSelection(state.getInt("policy",0));
            selectedId=state.getString("run");
            exportName=state.getString("exportName");exportBytes=state.getByteArray("exportBytes");
            exportFormat=PortableStorage.Format.valueOf(state.getString("exportFormat","JSON"));
            selectedDeal=state.getInt("selectedDeal",-1);selectedStep=state.getInt("selectedStep",-1);
            selectedSubject=state.getInt("selectedSubject",-1);selectedReason=state.getString("selectedReason");
            scroll.post(()->scroll.scrollTo(0,state.getInt("scroll")));
        }
        renderProgress();
        if(selectedId!=null)openRun(selectedId);
    }

    private void startRun() {
        try {
            int mode=contract.getSelectedItemPosition();
            AutomaticExperiment.Config config=new AutomaticExperiment.Config(Integer.parseInt(value(count)),
                    Integer.parseInt(value(cards)),Integer.parseInt(value(budget)),Math.min(4,mode),mode==5,
                    Long.parseLong(value(seed)),Long.parseLong(value(analysisSeed)),
                    policies.getJSONObject(policy.getSelectedItemPosition()).getString("id"));
            task(()->AutomaticExperiment.open(this,config,null),w->{
                selectedId=w.run.id;
                selected=null;
                details.removeAllViews();
                renderProgress();
            });
        } catch(IllegalArgumentException|JSONException error) { notice(error); }
    }

    private void renderProgress() {
        if(progress==null)return;
        AutomaticExperiment.Worker w=AutomaticExperiment.current();
        boolean running=w!=null&&w.running;
        boolean deep=AutomaticExperiment.activeDeep()!=null;
        start.setEnabled(!running&&!deep&&!loading);
        pause.setEnabled(running);
        stop.setEnabled(running);
        cancelDeep.setVisibility(deep?android.view.View.VISIBLE:android.view.View.GONE);
        String text=w==null?l("Нет запущенного эксперимента"):summary(w.run,w.progress);
        if(w!=null&&!w.storageError.isEmpty())text+="\n"+w.storageError;
        if(deep)text+=l("\nУглублённый анализ выполняется");
        if(!text.contentEquals(progress.getText()))progress.setText(text);
        if(w!=null&&!running&&!deep&&w.run.id.equals(selectedId)&&selected==null&&!loading&&w!=shownCompletion){
            shownCompletion=w;
            openRun(selectedId);
        }
    }

    private String summary(AutomaticExperimentArchive.Run run,AutomaticExperimentArchive.Progress p) {
        return state(p.state)+" · "+p.complete+"/"+run.config.count+l(" готово · ошибок ")+p.failed+
                l("\nНачато ")+p.started+l(" · без завершённого исхода ")+(p.started-p.next)+l(" · не начато ")+(run.config.count-p.started)+
                l(" · попыток ")+p.attempts+l(" · оценено раскладов ")+p.evaluated+
                l("\nВремя ")+p.elapsed+l(" мс · ЦП ")+p.cpu+l(" мс")+
                (p.lostBudget==0?"":l(" · резерв прерванных попыток ")+p.lostBudget+l(" мс"));
    }

    private String state(String state) {
        switch(state) {
            case "complete":return l("Завершено");
            case "running":return l("Выполняется");
            case "ready":return l("Готово к запуску");
            case "paused":return l("Пауза");
            case "stopped":return l("Остановлено");
            case "interrupted":return l("Процесс был прерван");
            case "resource-stop":return l("Пауза из-за нагрузки");
            case "budget-exhausted":return l("Лимит исчерпан");
            case "deadline":return l("Превышено время раздачи");
            case "engine-error":return l("Ошибка расчёта");
            default:return state;
        }
    }

    private void runs() {
        task(archive::runs,ids->{
            if(ids.isEmpty()){message(l("Архив запусков пуст"));return;}
            new AlertDialog.Builder(this).setTitle(l("Архив автоматических экспериментов"))
                    .setItems(ids.toArray(new String[0]),(d,n)->openRun(ids.get(n))).setNegativeButton(l("Закрыть"),null).show();
        });
    }

    private void openRun(String id) {
        AutomaticExperiment.Worker worker=AutomaticExperiment.current();
        if(worker!=null&&worker.running&&worker.run.id.equals(id)){
            selectedId=id;selected=null;return;
        }
        if(AutomaticExperiment.busy()) { message(l("Откройте архив по завершении фоновой операции."));return; }
        task(()->{
            synchronized(PairedExperiment.class) {
                if(AutomaticExperiment.busy())throw new IOException(l("Исследовательский расчёт уже выполняется"));
                return archive.recover(id);
            }
        },run->{
            selectedId=run.id;selected=run;
            showRun(run);
            if(selectedDeal>=0&&selectedDeal<run.progress.next)deal(run,selectedDeal,selectedStep,selectedReason,selectedSubject);
        });
    }

    private void showRun(AutomaticExperimentArchive.Run run) {
        details.removeAllViews();
        LinearLayout box=panel(details);
        heading(box,l("Результаты эксперимента"));
        label(box,summary(run,run.progress));
        label(box,run.config.policy+" · "+l(CONTRACTS[run.config.misere?5:run.config.trump])+
                l(" · карт ")+run.config.cards+l(" · предел выборки ")+run.config.budget+
                l("\nЗёрна ")+run.config.dealSeed+" / "+run.config.analysisSeed+"\n"+run.id);
        if(!run.compatible) {
            label(box,t("Движок не опознан или несовместим. Сохранённые раздачи доступны для просмотра.",
                    "The engine is unidentified or incompatible. Saved deals remain available for review."));
            button(box,t("Параметры для нового запуска","Use settings for a new run"),()->apply(run.config),false);
        }
        if(run.canResume()) button(box,l("Продолжить сохранённый запуск"),()->task(()->AutomaticExperiment.open(this,null,run.id),w->{
            selected=null;details.removeAllViews();renderProgress();
        }),true);
        button(box,l("Все раздачи и ошибки"),()->page(run,0),false);
        button(box,l("Каталог и отбор раздач"),()->catalogue(run),true);
        button(box,l("Диагностика ресурсов"),()->message(run.progress.device.isEmpty()?l("Измерения ещё отсутствуют"):run.progress.device),false);
        button(box,t("Частичные попытки","Partial attempts"),()->partialPage(run,0),false);
        String reportName="batch-"+run.id.substring(0,8);
        button(box,t("Копировать JSON отчёта","Copy report JSON"),()->task(()->ExperimentReports.automatic(run).toString(),this::copy),false);
        button(box,t("Сохранить JSON отчёта…","Save report JSON…"),()->task(()->ExperimentReports.utf8(ExperimentReports.automatic(run).toString()),
                bytes->pickExport(bytes,reportName)),false);
        button(box,t("Копировать CSV отчёта","Copy report CSV"),()->task(()->ExperimentReports.automaticCsv(ExperimentReports.automatic(run)),this::copy),false);
        button(box,t("Сохранить CSV отчёта…","Save report CSV…"),()->task(()->ExperimentReports.utf8(
                ExperimentReports.automaticCsv(ExperimentReports.automatic(run))),
                bytes->pickExport(bytes,reportName,PortableStorage.Format.CSV)),false);
        button(box,t("Читать и копировать отчёт","Read or copy report"),()->{
            String report=summary(run,run.progress)+"\n"+run.id+"\n"+run.config.policy+" · "+PairedExperiment.UNIFORM
                +"\n"+l(CONTRACTS[run.config.misere?5:run.config.trump])+l(" · карт ")+run.config.cards
                +l(" · предел выборки ")+run.config.budget+l("\nЗёрна ")+run.config.dealSeed+" / "+run.config.analysisSeed;
            new AlertDialog.Builder(this).setTitle(t("Отчёт","Report")).setMessage(report)
                .setPositiveButton(t("Копировать","Copy"),(d,n)->copy(report))
                .setNeutralButton(t("Сохранить текст…","Save text…"),(d,n)->pickExport(ExperimentReports.utf8(report),reportName,PortableStorage.Format.TEXT))
                .setNegativeButton(t("Закрыть","Close"),null).show();
        },false);
    }

    private void apply(AutomaticExperiment.Config config) {
        count.setText(Integer.toString(config.count));
        cards.setText(Integer.toString(config.cards));
        budget.setText(Integer.toString(config.budget));
        contract.setSelection(config.misere?5:config.trump);
        seed.setText(Long.toString(config.dealSeed));
        analysisSeed.setText(Long.toString(config.analysisSeed));
        for(int i=0;i<policies.length();i++)
            if(config.policy.equals(policies.optJSONObject(i).optString("id")))policy.setSelection(i);
        scroll.smoothScrollTo(0,0);
    }

    private void partialPage(AutomaticExperimentArchive.Run run,int offset) {
        task(()->archive.partialAttempts(run),ids->{
            if(ids.isEmpty()){message(t("Нет сохранённых частичных попыток","No saved partial attempts"));return;}
            int end=Math.min(ids.size(),offset+PAGE);
            String[] labels=new String[end-offset];
            for(int i=offset;i<end;i++)labels[i-offset]=t("Попытка ","Attempt ")+ids.get(i);
            AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(t("Частичные попытки","Partial attempts"))
                .setItems(labels,(d,n)->task(()->archive.attemptReport(run,ids.get(offset+n)),this::showAttempt))
                .setNegativeButton(t("Закрыть","Close"),null);
            if(offset>0)dialog.setNeutralButton(t("Предыдущие","Previous"),(d,n)->partialPage(run,offset-PAGE));
            if(end<ids.size())dialog.setPositiveButton(t("Следующие","Next"),(d,n)->partialPage(run,end));
            dialog.show();
        });
    }

    private void showAttempt(JSONObject report) {
        String data=report.toString();
        new AlertDialog.Builder(this).setTitle(t("Диагностика попытки","Attempt diagnostics")).setMessage(data)
            .setPositiveButton(t("Сохранить JSON…","Save JSON…"),(d,n)->pickExport(ExperimentReports.utf8(data),
                    "batch-attempt-"+report.optInt("attempt")))
            .setNeutralButton(t("Копировать JSON","Copy JSON"),(d,n)->copy(data))
            .setNegativeButton(t("Закрыть","Close"),null).show();
    }

    private void copy(String data) {
        android.content.ClipboardManager clipboard=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
        clipboard.setPrimaryClip(android.content.ClipData.newPlainText("Preferans Lab",data));
    }

    private void page(AutomaticExperimentArchive.Run run,int offset) {
        int end=Math.min(run.progress.next,offset+PAGE);
        task(()->{
            List<String> rows=new ArrayList<>();
            for(int n=offset;n<end;n++) {
                AutomaticExperimentArchive.Deal deal=archive.deal(run,n);
                rows.add("Раздача № "+(n+1)+" · "+(deal.complete?deal.taken+l(" взяток разыгрывающего"):state(deal.status)));
            }
            return rows;
        },rows->{
            AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(l("Раздачи ")+(end==0?0:offset+1)+"–"+end+l(" из ")+run.progress.next)
                    .setItems(rows.toArray(new String[0]),(d,n)->deal(run,offset+n,0,null,-1))
                    .setNegativeButton(l("Закрыть"),null);
            if(end<run.progress.next)dialog.setPositiveButton(l("Следующие"), (d,n)->page(run,end));
            if(offset>0)dialog.setNeutralButton(l("Предыдущие"),(d,n)->page(run,Math.max(0,offset-PAGE)));
            dialog.show();
        });
    }

    private void deal(AutomaticExperimentArchive.Run run,int index,int step,String reason,int subjectSeat) {
        task(()->archive.deal(run,index),d->{
            String title=t("Раздача № ","Deal ")+(d.index+1);
            if(!d.complete){
                try {showAttempt(ExperimentReports.attempt(run,d.document,d.evaluated));}
                catch(JSONException invalid){notice(invalid);}
                return;
            }
            selectedDeal=index;selectedStep=step;selectedReason=reason;selectedSubject=subjectSeat;
            boolean overview=step<0;
            int replayStep=overview?0:step;
            String text=(subjectSeat<0?"":observedSeat(subjectSeat)+"\n")+(reason==null?"":reason+"\n")+l("Наблюдение · ")+d.taken+l(" взяток разыгрывающего")+
                    l("\nСохранено ходов ")+d.path.length+l(" · оценено раскладов ")+d.evaluated;
            try {
                if(overview) {
                    text+=l("\nНачало исходной раздачи · первый ход у игрока ")+(d.leader+1);
                } else {
                    AutomaticExperimentArchive.Observation view=d.observation(step);
                    text+=l("\nХод ")+(step+1)+l(" · игрок ")+(view.actor+1)+l("\nСведения игрока · ")+view.method+
                            " · N="+view.support+" · n="+view.denominator;
                    if(view.denominator>0)text+=l("\nГолосование · ")+CardOrder.label(view.voting)+l(" / Ожидаемые взятки · ")+CardOrder.label(view.expected)
                            +l("\nСыграно ")+CardOrder.label(view.selected)+" · "+view.policy+estimateRows(view);
                }
                List<String> tags=new ArrayList<>();
                for(DealTriage.Finding hit:DealTriage.classify(d,settings))tags.add(l(hit.category.label));
                if(!tags.isEmpty())text+=l("\nКатегории · ")+String.join(" · ",tags);
            } catch(JSONException error){notice(error);return;}
            ScrollView body=new ScrollView(this);
            LinearLayout actions=column();actions.setBackgroundColor(TableActivity.NAVY);
            actions.setPadding(dp(12),0,dp(12),dp(10));body.addView(actions);
            label(actions,text);
            AlertDialog dialog=new AlertDialog.Builder(this).setTitle(title).setView(body)
                    .setNegativeButton(l("Закрыть"),null).create();
            button(actions,t("Решения по ходам","Decisions by move"),()->{
                dialog.dismiss();
                decisions(run,d);
            },true);
            String replay=overview?t("Начало раздачи в учебном столе","Start of deal in training table"):t("Учебный стол","Training table");
            button(actions,replay+l(" · закрытый расчёт"),()->{
                dialog.dismiss();task(()->d.training(replayStep,false),this::openTable);
            },true);
            button(actions,replay+l(" · открытый расчёт и варианты"),()->{
                dialog.dismiss();task(()->d.training(replayStep,true),this::openTable);
            },false);
            button(actions,l("Экспорт учебной позиции"),()->task(()->d.training(replayStep,true).export(),
                    bytes->pickExport(bytes,"automatic-"+(index+1)+".json")),false);
            button(actions,l("Экспорт исходной записи JSON"),()->task(()->new JSONObject().put("schema","org.preferanslab.automatic-export/1")
                    .put("identity",run.identity).put("record",d.document)
                    .toString().getBytes(StandardCharsets.UTF_8),bytes->pickExport(bytes,"automatic-raw-"+(index+1)+".json")),false);
            dialog.setOnDismissListener(closed->{selectedDeal=-1;selectedStep=-1;selectedReason=null;selectedSubject=-1;});
            dialog.show();
        });
    }

    private void decisions(AutomaticExperimentArchive.Run run,AutomaticExperimentArchive.Deal deal) {
        try {
            String[] labels=new String[deal.path.length];
            for(int i=0;i<labels.length;i++) {
                AutomaticExperimentArchive.Observation step=deal.observation(i);
                labels[i]=t("Ход ","Move ")+(i+1)+" · "+t("игрок ","seat ")+(step.actor+1)+" · "+CardOrder.label(step.selected);
            }
            new AlertDialog.Builder(this).setTitle(t("Решения по ходам","Decisions by move"))
                .setItems(labels,(d,n)->deal(run,deal.index,n,null,-1))
                .setNegativeButton(t("Закрыть","Close"),null).show();
        } catch(JSONException invalid){notice(invalid);}
    }

    private String estimateRows(AutomaticExperimentArchive.Observation step) {
        StringBuilder text=new StringBuilder(l("\nИсторическая оценка · средние взятки разыгрывающего, голоса"));
        for(AutomaticExperimentArchive.Move m:step.moves)
            text.append("\n").append(CardOrder.label(m.card)).append(" · ").append(m.sum).append('/').append(step.denominator)
                    .append(" · ").append(m.votes).append('/').append(step.denominator);
        return text.toString();
    }

    private String observedSeat(int seat) {return l("Наблюдение по раздаче · игрок ")+(seat+1);}

    private void openTable(TrainingScenario scenario) {
        try{TrainingSetupActivity.open(this,scenario);}
        catch(JSONException e){notice(e);}
    }

    private void catalogue(AutomaticExperimentArchive.Run run) {
        task(()->DealTriage.scan(archive,run,settings,null),catalogue->{
            LinearLayout box=panel(details);
            heading(box,l("Отбор раздач"));
            label(box,l("Осмотрено ")+catalogue.scanned+"/"+run.progress.next+
                    l(". Сортировка внутри каждой категории. Модель двойного открытого расчёта использует равновероятные допустимые расклады. Частота выборки не является прогнозом результата."));
            button(box,l("Пороги, категории и пределы"),()->triageSettings(run),false);
            if(run.compatible)button(box,l("Углубить анализ отмеченных позиций"),()->deepen(run,catalogue),true);
            button(box,l("Сохранённые углублённые расчёты"),()->task(()->archive.comparisons(run),names->{
                if(names.isEmpty()){message(l("Углублённый расчёт ещё не запускался."));return;}
                String[] labels=new String[names.size()];
                java.text.DateFormat format=java.text.DateFormat.getDateTimeInstance();
                for(int i=0;i<names.size();i++)labels[i]=format.format(new java.util.Date(Long.parseLong(names.get(i).substring(7,20))));
                new AlertDialog.Builder(this).setTitle(l("Углублённые расчёты")).setItems(labels,(d,i)->
                        task(()->archive.comparison(run,names.get(i)),report->showDeep(run,report))).setNegativeButton(l("Закрыть"),null).show();
            }),false);
            for(DealTriage.Category category:DealTriage.Category.values()) {
                if(category==DealTriage.Category.BIDDING){label(box,l(category.label)+l(" · недоступно: старт после сноса"));continue;}
                if(category==DealTriage.Category.UNSTABLE){label(box,l(category.label)+l(" · см. углублённый расчёт"));continue;}
                if(settings.categories.contains(category))
                    button(box,l(category.label)+" · "+catalogue.count(category),()->findings(run,category,catalogue),false);
            }
            button(box,l("Все раздачи"),()->page(run,0),false);
        });
    }

    private void findings(AutomaticExperimentArchive.Run run,DealTriage.Category category,DealTriage.Catalogue catalogue) {
        List<DealTriage.Finding> rows=catalogue.rows.get(category);
        if(rows.isEmpty()) {message(l("В категории нет раздач."));return;}
        new AlertDialog.Builder(this).setTitle(l(category.label)+" · "+rows.size()+l(" показано"))
                .setItems(new String[]{l("По показателю категории"),l("По номеру раздачи"),t("Экспорт страницы каталога","Export catalogue page")},(d,i)->{
                    if(i==2){exportCategory(run,category,catalogue);return;}
                    List<DealTriage.Finding> sorted=new ArrayList<>(rows);
                    if(i==1)sorted.sort(Comparator.comparingInt(f->f.deal));
                    findingPage(run,category,sorted,0);
                }).setNegativeButton(l("Закрыть"),null).show();
    }

    private void exportCategory(AutomaticExperimentArchive.Run run,DealTriage.Category category,DealTriage.Catalogue catalogue) {
        int selected=catalogue.rows.get(category).size();
        if(selected<=PAGE){exportCategoryPage(run,category,catalogue,0);return;}
        String[] ranges=new String[(selected+PAGE-1)/PAGE];
        for(int i=0;i<ranges.length;i++)ranges[i]=(i*PAGE+1)+"–"+Math.min(selected,(i+1)*PAGE);
        new AlertDialog.Builder(this).setTitle(t("Страница каталога для экспорта","Catalogue page to export"))
            .setItems(ranges,(d,n)->exportCategoryPage(run,category,catalogue,n*PAGE))
            .setNegativeButton(l("Закрыть"),null).show();
    }

    private void exportCategoryPage(AutomaticExperimentArchive.Run run,DealTriage.Category category,
                                    DealTriage.Catalogue catalogue,int offset) {
        DealTriage.Settings snapshot=settings;
        task(()->ExperimentReports.catalogue(run,snapshot,category,catalogue,offset,PAGE),report->{
            String name="batch-"+category.name().toLowerCase(java.util.Locale.ROOT)+"-"+(offset+1);
            new AlertDialog.Builder(this).setTitle(t("Экспорт страницы каталога","Export catalogue page"))
                .setItems(new String[]{"JSON","CSV",t("Копировать JSON","Copy JSON"),t("Копировать CSV","Copy CSV")},(d,n)->task(
                        ()->n%2==0?report.toString():ExperimentReports.catalogueCsv(report),
                        value->{if(n>=2)copy(value);else pickExport(ExperimentReports.utf8(value),name,
                                n==0?PortableStorage.Format.JSON:PortableStorage.Format.CSV);}))
                .setNegativeButton(l("Закрыть"),null).show();
        });
    }

    private String findingReason(DealTriage.Finding finding) {
        if(!LabUi.english(this))return finding.reason;
        String quantity=String.format(java.util.Locale.ROOT,"%.4f",finding.quantity);
        switch(finding.category) {
        case MISERE:return "Observed declarer tricks · "+(int)finding.quantity;
        case DISTRIBUTION:return "Cards in one suit · "+(int)finding.quantity+" · revealed after play";
        case REGRET:return "Best minus played signed mean · "+quantity+" tricks";
        case CLOSE:return "Gap between the two best signed means · "+quantity+" tricks";
        case DISAGREEMENT:return "Expected tricks vs voting · signed mean gap "+quantity+" tricks";
        case SURPRISE:return "Smoothed two-tail model score · "+quantity;
        case EXEMPLARY:return "Favorable extreme outcome · modeled regret "+quantity+" tricks";
        default:return finding.reason;
        }
    }

    private void findingPage(AutomaticExperimentArchive.Run run,DealTriage.Category category,List<DealTriage.Finding> rows,int offset) {
        int end=Math.min(rows.size(),offset+PAGE);
        String[] labels=new String[end-offset];
        for(int i=offset;i<end;i++) {
            DealTriage.Finding f=rows.get(i);
            String context=f.step>=0?l(" · ход ")+(f.step+1)+l(" · игрок ")+(f.actor+1):
                    f.subjectSeat>=0?" · "+observedSeat(f.subjectSeat):"";
            labels[i-offset]="№ "+(f.deal+1)+context+"\n"+findingReason(f)+(f.worlds>0?"\nn="+f.worlds+" / N="+f.support:"");
        }
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(l(category.label)+" · "+(offset+1)+"–"+end+" / "+rows.size())
                .setItems(labels,(d,n)->{
                    DealTriage.Finding f=rows.get(offset+n);
                    deal(run,f.deal,f.step,findingReason(f),f.subjectSeat);
                }).setNegativeButton(l("Закрыть"),null);
        if(end<rows.size())dialog.setPositiveButton(l("Следующие"),(d,n)->findingPage(run,category,rows,end));
        if(offset>0)dialog.setNeutralButton(l("Предыдущие"),(d,n)->findingPage(run,category,rows,Math.max(0,offset-PAGE)));
        dialog.show();
    }

    private void triageSettings(AutomaticExperimentArchive.Run run) {
        ScrollView scroller=new ScrollView(this);
        LinearLayout form=column();form.setPadding(dp(16),0,dp(16),0);scroller.addView(form);
        form.setBackgroundColor(TableActivity.NAVY);
        int[] limits={10,30,50,100,10000},depths={128,512,1024};
        Spinner maximum=choose(form,l("Лимит в категории"),new String[]{"10","30","50","100",l("Все")},option(limits,settings.limit));
        Spinner depth=choose(form,l("Раскладов на ход при углублении"),new String[]{"128","512","1024"},option(depths,settings.deep));
        EditText tail=decimal(form,l("Граница двух хвостов модели"),settings.surprise);
        EditText regret=decimal(form,l("Сожаление от (взятки)"),settings.regret);
        EditText close=decimal(form,l("Близкий выбор до (взятки)"),settings.close);
        EditText suit=number(form,l("Необычная длина масти от"),Integer.toString(settings.suitLength),false);
        List<android.widget.CheckBox> choices=new ArrayList<>();
        for(DealTriage.Category c:DealTriage.Category.values()){
            android.widget.CheckBox item=new android.widget.CheckBox(this);
            item.setText(l(c.label));item.setTextColor(TableActivity.IVORY);item.setChecked(settings.categories.contains(c));
            item.setEnabled(c!=DealTriage.Category.ERROR&&c!=DealTriage.Category.BIDDING);
            form.addView(item);choices.add(item);
        }
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(l("Отбор раздач")).setView(scroller)
                .setPositiveButton(l("Применить"),null).setNegativeButton(l("Отмена"),null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            try {
                EnumSet<DealTriage.Category> enabled=EnumSet.noneOf(DealTriage.Category.class);
                for(DealTriage.Category c:DealTriage.Category.values())if(choices.get(c.ordinal()).isChecked())enabled.add(c);
                settings=new DealTriage.Settings(enabled,limits[maximum.getSelectedItemPosition()],depths[depth.getSelectedItemPosition()],
                        Double.parseDouble(value(tail)),Double.parseDouble(value(regret)),Double.parseDouble(value(close)),
                        Integer.parseInt(value(suit)));
                if(!getSharedPreferences("triage_settings_v1",MODE_PRIVATE).edit()
                        .putString("settings",settings.document().toString()).commit())
                    throw new IllegalStateException(t("Не удалось сохранить параметры","Could not save settings"));
                dialog.dismiss();showRun(run);catalogue(run);
            } catch(IllegalArgumentException|IllegalStateException|JSONException invalid){notice(invalid);}
        });
    }

    private int option(int[] values,int chosen) {
        for(int i=0;i<values.length;i++)if(values[i]==chosen)return i;
        throw new IllegalArgumentException(l("Недоступный предел"));
    }

    private void deepen(AutomaticExperimentArchive.Run run,DealTriage.Catalogue catalogue) {
        DealTriage.Settings requested=settings;
        AutomaticExperiment.Control control=new AutomaticExperiment.Control(new DeviceResources(getApplicationContext())::read);
        task(()->{
            AutomaticExperiment.reserveDeep(control);
            try{return DealTriage.deepen(archive,run,requested,catalogue,control);}
            finally{AutomaticExperiment.releaseDeep();}
        },report->showDeep(run,report));
    }

    private void showDeep(AutomaticExperimentArchive.Run run,JSONObject report) {
        if(report==null){message(l("Углублённый расчёт ещё не запускался."));return;}
        JSONArray rows=report.optJSONArray("rows");
        String[] actions=new String[rows.length()];
        int changed=0,errors=0;
        for(int i=0;i<rows.length();i++) {
            JSONObject row=rows.optJSONObject(i);
            boolean unstable=row.optBoolean("unstable");
            if(unstable)changed++;
            if(row.optString("status").equals("error"))errors++;
            actions[i]="№ "+(row.optInt("deal")+1)+l(" · ход ")+(row.optInt("step")+1)+l(" · игрок ")+(row.optInt("actor")+1)+
                    " · "+(unstable?l("выбор изменился"):row.optString("status"))+
                    l("\nИсходное n=")+row.optInt("originalWorlds")+l(" · углублённое n=")+row.optString("actualWorlds",l("нет"));
            if(row.has("selected"))actions[i]+=" · "+CardOrder.label(row.optInt("originalCard"))+" → "+CardOrder.label(row.optInt("selected"));
            if(row.has("diagnostic"))actions[i]+=" · "+row.optString("diagnostic");
        }
        LinearLayout box=panel(details);
        heading(box,l("Углублённый анализ"));
        label(box,state(report.optString("status"))+l(" · выбор изменился ")+changed+l(" · ошибок ")+errors+
                l("\nПроверено опубликованных записей ")+report.optInt("sourceNext")+
                l(" · позиций ")+report.optInt("attempted")+l(" · повторов шаблона ")+report.optInt("duplicatePatterns")+
                l(" · подтверждено ")+report.optInt("completedAllocations")+l(" из зарезервированных ")+report.optInt("allocationsReserved")+
                l("\nТе же сведения и зерно. Выборки разной глубины могут пересекаться. Изменение выбора — наблюдение при смене глубины."));
        for(int i=0;i<actions.length;i++){
            JSONObject row=rows.optJSONObject(i);
            String reason=actions[i];
            button(box,reason,()->deal(run,row.optInt("deal"),row.optInt("step"),reason,-1),false);
        }
    }

    private void pickExport(byte[] bytes,String suggested) {
        pickExport(bytes,suggested,PortableStorage.Format.JSON);
    }

    private void pickExport(byte[] bytes,String suggested,PortableStorage.Format format) {
        if(bytes.length>PortableDeal.MAX_BYTES){message(t("Файл слишком велик","Report exceeds the export limit"));return;}
        EditText name=new EditText(this);
        name.setSingleLine(true);name.setText(suggested);name.setContentDescription("Имя файла");
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(l("Имя JSON файла")).setView(name)
                .setPositiveButton(l("Папка"),null).setNegativeButton(l("Отмена"),null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            try {
                exportName=PortableStorage.filename(value(name),format);
                exportFormat=format;
                exportBytes=bytes;
                startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                        |Intent.FLAG_GRANT_WRITE_URI_PERMISSION|Intent.FLAG_GRANT_PREFIX_URI_PERMISSION),EXPORT);
                dialog.dismiss();
            } catch(IOException|RuntimeException error){notice(error);}
        });
    }

    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if(request!=EXPORT)return;
        byte[] bytes=exportBytes;String filename=exportName;PortableStorage.Format format=exportFormat;
        exportBytes=null;exportName=null;
        if(result!=RESULT_OK||data==null||data.getData()==null||bytes==null)return;
        Uri dir=data.getData();
        task(()->new PortableStorage(this).publish(dir,filename,bytes,format),saved->message(l("Сохранено ")+filename+"\n"+saved));
    }

    private <T> void task(Callable<T> read,Consumer<T> display) {
        if(loading||isDestroyed())return;
        loading=true;
        io.execute(()->{
            try {
                T result=read.call();
                ui.post(()->{loading=false;if(!isDestroyed())display.accept(result);});
            } catch(Exception|LinkageError failure) {
                ui.post(()->{loading=false;if(!isDestroyed())notice(failure);});
            }
        });
    }

    private void notice(Throwable failure){message(failure.getMessage()==null?l("Операция завершилась ошибкой"):failure.getMessage());}
    private void message(String text){new AlertDialog.Builder(this).setMessage(text).setPositiveButton(l("Закрыть"),null).show();}
    @Override protected void onStart(){super.onStart();ui.post(tick);}
    @Override protected void onStop(){ui.removeCallbacks(tick);super.onStop();}
    @Override protected void onDestroy(){io.shutdown();super.onDestroy();}
    @Override protected void onSaveInstanceState(Bundle out){
        super.onSaveInstanceState(out);
        if(count==null)return;
        out.putString("count",value(count));out.putString("cards",value(cards));out.putString("budget",value(budget));
        out.putString("seed",value(seed));out.putString("analysis",value(analysisSeed));
        out.putInt("contract",contract.getSelectedItemPosition());out.putInt("policy",policy.getSelectedItemPosition());
        out.putString("run",selectedId);out.putString("exportName",exportName);out.putByteArray("exportBytes",exportBytes);
        out.putString("exportFormat",exportFormat.name());out.putInt("scroll",scroll.getScrollY());
        out.putInt("selectedDeal",selectedDeal);out.putInt("selectedStep",selectedStep);
        out.putInt("selectedSubject",selectedSubject);out.putString("selectedReason",selectedReason);
    }

    private String t(String ru,String en){return LabUi.text(this,ru,en);}
    private String l(String ru){return LabTranslations.label(this,ru);}
    private int dp(int value){return Math.round(value*getResources().getDisplayMetrics().density);}
    private static String value(EditText input){return input.getText().toString().trim();}
    private LinearLayout column(){return LabUi.column(this);}
    private LinearLayout panel(LinearLayout owner){return LabUi.panel(owner);}
    private TextView label(LinearLayout owner,String text){return LabUi.label(owner,text,15,TableActivity.IVORY);}
    private void heading(LinearLayout owner,String text){LabUi.heading(owner,text);}
    private Button button(LinearLayout owner,String title,Runnable run,boolean primary){return LabUi.button(owner,title,run,primary);}

    private EditText number(LinearLayout owner,String title,String initial,boolean signed){
        TextView caption=label(owner,title);
        EditText field=new EditText(this);LabUi.associate(caption,field);
        field.setContentDescription(title);field.setTextColor(TableActivity.IVORY);field.setSingleLine(true);
        field.setInputType(InputType.TYPE_CLASS_NUMBER|(signed?InputType.TYPE_NUMBER_FLAG_SIGNED:0));
        field.setText(initial);owner.addView(field);return field;
    }
    private EditText decimal(LinearLayout owner,String title,double initial){
        EditText field=number(owner,title,Double.toString(initial),false);
        field.setInputType(InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_DECIMAL);return field;
    }
    private Spinner choose(LinearLayout owner,String title,String[] names,int selected){
        TextView caption=label(owner,title);
        Spinner field=new Spinner(this);LabUi.associate(caption,field);
        field.setContentDescription(title);
        ArrayAdapter<String> adapter=new ArrayAdapter<String>(this,android.R.layout.simple_spinner_item, Arrays.asList(names)){
            @Override public android.view.View getView(int index,android.view.View previous, ViewGroup parent){
                TextView text=(TextView)super.getView(index,previous,parent);
                LabUi.choiceText(text,true);
                return text;
            }
        };
        field.setMinimumHeight(dp(48));
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        field.setAdapter(adapter);field.setSelection(selected);owner.addView(field);return field;
    }
}
