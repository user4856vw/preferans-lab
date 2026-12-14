package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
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
    private boolean loading;
    private AutomaticExperiment.Worker shownCompletion;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        archive=new AutomaticExperimentArchive(this);
        scroll=new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(TableActivity.NAVY);
        scroll.setOnApplyWindowInsetsListener((view,insets)->{
            view.setPadding(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                    insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());
            return insets;
        });
        LinearLayout root=column();
        root.setPadding(dp(16),dp(14),dp(16),dp(26));
        scroll.addView(root);
        setContentView(scroll);
        heading(root,"Автоматические эксперименты");
        LinearLayout form=panel(root);
        try {
            policies=new JSONArray(PairedExperiment.registry());
            String[] labels=new String[policies.length()];
            for(int i=0;i<labels.length;i++) {
                JSONObject row=policies.getJSONObject(i);
                labels[i]=row.getString("label")+" · "+row.getString("id");
            }
            policy=choose(form,"Политика всех трёх игроков",labels,0);
        } catch(JSONException|LinkageError failure) {
            label(form,"Реестр политик недоступен.");
            return;
        }
        contract=choose(form,"Вид игры",CONTRACTS,4);
        label(form,"Старт после сноса. Торговля, вист и распасы недоступны для этих экспериментов.");
        count=number(form,"Количество раздач (1–10000)","10",false);
        cards=number(form,"Карт на руке (1–10)","4",false);
        budget=number(form,"Максимум моделируемых раскладов на ход","64",false);
        SecureRandom random=new SecureRandom();
        seed=number(form,"Зерно раздач",Long.toString(random.nextLong()),true);
        analysisSeed=number(form,"Независимое зерно моделирования",Long.toString(random.nextLong()),true);
        label(form,"Выборка без повторов. Один фоновый поток. При паузе текущая раздача начнётся заново по сохранённому зерну.");
        start=button(form,"Начать эксперимент",this::startRun,true);
        pause=button(form,"Пауза",()->{AutomaticExperiment.Worker w=AutomaticExperiment.current();if(w!=null&&w.running)w.control.pause();},false);
        stop=button(form,"Остановить",()->new AlertDialog.Builder(this).setTitle("Остановить запуск?")
                .setMessage("Готовые раздачи сохранятся. Остановленный запуск нельзя продолжить.")
                .setNegativeButton("Отмена",null).setPositiveButton("Остановить",(d,w)->{
                    AutomaticExperiment.Worker active=AutomaticExperiment.current();
                    if(active!=null&&active.running)active.control.stop();
                }).show(),false);
        progress=label(form,"");
        button(form,"Архив запусков",this::runs,false);
        cancelDeep=button(form,"Прервать углублённый анализ",()->{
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
        String text=w==null?"Нет запущенного эксперимента":summary(w.run,w.progress);
        if(w!=null&&!w.storageError.isEmpty())text+="\n"+w.storageError;
        if(deep)text+="\nУглублённый анализ выполняется";
        if(!text.contentEquals(progress.getText()))progress.setText(text);
        if(w!=null&&!running&&!deep&&w.run.id.equals(selectedId)&&selected==null&&!loading&&w!=shownCompletion){
            shownCompletion=w;
            openRun(selectedId);
        }
    }

    private static String summary(AutomaticExperimentArchive.Run run,AutomaticExperimentArchive.Progress p) {
        return state(p.state)+" · "+p.complete+"/"+run.config.count+" готово · ошибок "+p.failed+
                "\nНачато "+p.started+" · без завершённого исхода "+(p.started-p.next)+" · не начато "+(run.config.count-p.started)+
                " · попыток "+p.attempts+" · оценено раскладов "+p.evaluated+
                "\nВремя "+p.elapsed+" мс · ЦП "+p.cpu+" мс"+
                (p.lostBudget==0?"":" · резерв прерванных попыток "+p.lostBudget+" мс");
    }

    private static String state(String state) {
        switch(state) {
            case "complete":return "Завершено";
            case "running":return "Выполняется";
            case "ready":return "Готово к запуску";
            case "paused":return "Пауза";
            case "stopped":return "Остановлено";
            case "interrupted":return "Процесс был прерван";
            case "resource-stop":return "Пауза из-за нагрузки";
            case "budget-exhausted":return "Лимит исчерпан";
            case "deadline":return "Превышено время раздачи";
            case "engine-error":return "Ошибка расчёта";
            default:return state;
        }
    }

    private void runs() {
        task(archive::runs,ids->{
            if(ids.isEmpty()){message("Архив запусков пуст");return;}
            new AlertDialog.Builder(this).setTitle("Архив автоматических экспериментов")
                    .setItems(ids.toArray(new String[0]),(d,n)->openRun(ids.get(n))).setNegativeButton("Закрыть",null).show();
        });
    }

    private void openRun(String id) {
        AutomaticExperiment.Worker worker=AutomaticExperiment.current();
        if(worker!=null&&worker.running&&worker.run.id.equals(id)){
            selectedId=id;selected=null;return;
        }
        if(AutomaticExperiment.busy()) { message("Откройте архив по завершении фоновой операции.");return; }
        task(()->{
            synchronized(PairedExperiment.class) {
                if(AutomaticExperiment.busy())throw new IOException("Исследовательский расчёт уже выполняется");
                return archive.recover(id);
            }
        },run->{
            selectedId=run.id;selected=run;
            showRun(run);
        });
    }

    private void showRun(AutomaticExperimentArchive.Run run) {
        details.removeAllViews();
        LinearLayout box=panel(details);
        heading(box,"Результаты эксперимента");
        label(box,summary(run,run.progress));
        label(box,run.config.policy+" · "+CONTRACTS[run.config.misere?5:run.config.trump]+
                " · карт "+run.config.cards+" · предел выборки "+run.config.budget+
                "\nЗёрна "+run.config.dealSeed+" / "+run.config.analysisSeed+"\n"+run.id);
        if(run.canResume()) button(box,"Продолжить сохранённый запуск",()->task(()->AutomaticExperiment.open(this,null,run.id),w->{
            selected=null;details.removeAllViews();renderProgress();
        }),true);
        button(box,"Все раздачи и ошибки",()->page(run,0),false);
        button(box,"Каталог и отбор раздач",()->catalogue(run),true);
        button(box,"Диагностика ресурсов",()->message(run.progress.device.isEmpty()?"Измерения ещё отсутствуют":run.progress.device),false);
    }

    private void page(AutomaticExperimentArchive.Run run,int offset) {
        int end=Math.min(run.progress.next,offset+PAGE);
        task(()->{
            List<String> rows=new ArrayList<>();
            for(int n=offset;n<end;n++) {
                AutomaticExperimentArchive.Deal deal=archive.deal(run,n);
                rows.add("Раздача № "+(n+1)+" · "+(deal.complete?deal.taken+" взяток разыгрывающего":state(deal.status)));
            }
            return rows;
        },rows->{
            AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle("Раздачи "+(end==0?0:offset+1)+"–"+end+" из "+run.progress.next)
                    .setItems(rows.toArray(new String[0]),(d,n)->deal(run,offset+n,0,null,-1))
                    .setNegativeButton("Закрыть",null);
            if(end<run.progress.next)dialog.setPositiveButton("Следующие", (d,n)->page(run,end));
            if(offset>0)dialog.setNeutralButton("Предыдущие",(d,n)->page(run,Math.max(0,offset-PAGE)));
            dialog.show();
        });
    }

    private void deal(AutomaticExperimentArchive.Run run,int index,int step,String reason,int subjectSeat) {
        task(()->archive.deal(run,index),d->{
            String title="Раздача № "+(d.index+1);
            if(!d.complete){
                message(title+"\n"+state(d.status)+"\n"+d.outcome.optString("diagnostic")+
                        "\nПодтверждённые ходы "+d.path.length+" · оценено раскладов "+d.evaluated);
                return;
            }
            boolean overview=step<0;
            int replayStep=overview?0:step;
            String text=(subjectSeat<0?"":observedSeat(subjectSeat)+"\n")+(reason==null?"":reason+"\n")+"Наблюдение · "+d.taken+" взяток разыгрывающего"+
                    "\nСохранено ходов "+d.path.length+" · оценено раскладов "+d.evaluated;
            try {
                if(overview) {
                    text+="\nНачало исходной раздачи · первый ход у игрока "+(d.leader+1);
                } else {
                    AutomaticExperimentArchive.Observation view=d.observation(step);
                    text+="\nХод "+(step+1)+" · игрок "+(view.actor+1)+"\nСведения игрока · "+view.method+
                            " · N="+view.support+" · n="+view.denominator;
                    if(view.denominator>0)text+="\nГолосование · "+CardOrder.label(view.voting)+" / Ожидаемые взятки · "+CardOrder.label(view.expected)
                            +"\nСыграно "+CardOrder.label(view.selected)+" · "+view.policy+estimateRows(view);
                }
                List<String> tags=new ArrayList<>();
                for(DealTriage.Finding hit:DealTriage.classify(d,settings))tags.add(hit.category.label);
                if(!tags.isEmpty())text+="\nКатегории · "+String.join(" · ",tags);
            } catch(JSONException error){notice(error);return;}
            ScrollView body=new ScrollView(this);
            LinearLayout actions=column();actions.setBackgroundColor(TableActivity.NAVY);
            actions.setPadding(dp(12),0,dp(12),dp(10));body.addView(actions);
            label(actions,text);
            AlertDialog dialog=new AlertDialog.Builder(this).setTitle(title).setView(body)
                    .setNegativeButton("Закрыть",null).create();
            String replay=overview?"Начало раздачи в учебном столе":"Учебный стол";
            button(actions,replay+" · закрытый расчёт",()->{
                dialog.dismiss();task(()->d.training(replayStep,false),this::openTable);
            },true);
            button(actions,replay+" · открытый расчёт и варианты",()->{
                dialog.dismiss();task(()->d.training(replayStep,true),this::openTable);
            },false);
            button(actions,"Экспорт учебной позиции",()->task(()->d.training(replayStep,true).export(),
                    bytes->pickExport(bytes,"automatic-"+(index+1)+".json")),false);
            button(actions,"Экспорт исходной записи JSON",()->task(()->new JSONObject().put("schema","org.preferanslab.automatic-export/1")
                    .put("identity",run.identity).put("record",d.document)
                    .toString().getBytes(StandardCharsets.UTF_8),bytes->pickExport(bytes,"automatic-raw-"+(index+1)+".json")),false);
            dialog.show();
        });
    }

    private static String estimateRows(AutomaticExperimentArchive.Observation step) {
        StringBuilder text=new StringBuilder("\nИсторическая оценка · средние взятки разыгрывающего, голоса");
        for(AutomaticExperimentArchive.Move m:step.moves)
            text.append("\n").append(CardOrder.label(m.card)).append(" · ").append(m.sum).append('/').append(step.denominator)
                    .append(" · ").append(m.votes).append('/').append(step.denominator);
        return text.toString();
    }

    private static String observedSeat(int seat) {return "Наблюдение по раздаче · игрок "+(seat+1);}

    private void openTable(TrainingScenario scenario) {
        try{TrainingSetupActivity.open(this,scenario);}
        catch(JSONException e){notice(e);}
    }

    private void catalogue(AutomaticExperimentArchive.Run run) {
        task(()->DealTriage.scan(archive,run,settings,null),catalogue->{
            LinearLayout box=panel(details);
            heading(box,"Отбор раздач");
            label(box,"Осмотрено "+catalogue.scanned+"/"+run.progress.next+
                    ". Сортировка внутри каждой категории. Модель двойного открытого расчёта использует равновероятные допустимые расклады. Частота выборки не является прогнозом результата.");
            button(box,"Пороги, категории и пределы",()->triageSettings(run),false);
            button(box,"Углубить анализ отмеченных позиций",()->deepen(run,catalogue),true);
            button(box,"Сохранённые углублённые расчёты",()->task(()->archive.comparisons(run),names->{
                if(names.isEmpty()){message("Углублённый расчёт ещё не запускался.");return;}
                String[] labels=new String[names.size()];
                java.text.DateFormat format=java.text.DateFormat.getDateTimeInstance();
                for(int i=0;i<names.size();i++)labels[i]=format.format(new java.util.Date(Long.parseLong(names.get(i).substring(7,20))));
                new AlertDialog.Builder(this).setTitle("Углублённые расчёты").setItems(labels,(d,i)->
                        task(()->archive.comparison(run,names.get(i)),report->showDeep(run,report))).setNegativeButton("Закрыть",null).show();
            }),false);
            for(DealTriage.Category category:DealTriage.Category.values()) {
                if(category==DealTriage.Category.BIDDING){label(box,category.label+" · недоступно: старт после сноса");continue;}
                if(category==DealTriage.Category.UNSTABLE){label(box,category.label+" · см. углублённый расчёт");continue;}
                if(settings.categories.contains(category))
                    button(box,category.label+" · "+catalogue.count(category),()->findings(run,category,catalogue.rows.get(category)),false);
            }
            button(box,"Все раздачи",()->page(run,0),false);
        });
    }

    private void findings(AutomaticExperimentArchive.Run run,DealTriage.Category category,List<DealTriage.Finding> rows) {
        if(rows.isEmpty()) {message("В категории нет раздач.");return;}
        new AlertDialog.Builder(this).setTitle(category.label+" · "+rows.size()+" показано")
                .setItems(new String[]{"По показателю категории","По номеру раздачи"},(d,i)->{
                    List<DealTriage.Finding> sorted=new ArrayList<>(rows);
                    if(i==1)sorted.sort(Comparator.comparingInt(f->f.deal));
                    findingPage(run,category,sorted,0);
                }).setNegativeButton("Закрыть",null).show();
    }

    private void findingPage(AutomaticExperimentArchive.Run run,DealTriage.Category category,List<DealTriage.Finding> rows,int offset) {
        int end=Math.min(rows.size(),offset+PAGE);
        String[] labels=new String[end-offset];
        for(int i=offset;i<end;i++) {
            DealTriage.Finding f=rows.get(i);
            String context=f.step>=0?" · ход "+(f.step+1)+" · игрок "+(f.actor+1):
                    f.subjectSeat>=0?" · "+observedSeat(f.subjectSeat):"";
            labels[i-offset]="№ "+(f.deal+1)+context+"\n"+f.reason+(f.worlds>0?"\nn="+f.worlds+" / N="+f.support:"");
        }
        AlertDialog.Builder dialog=new AlertDialog.Builder(this).setTitle(category.label+" · "+(offset+1)+"–"+end+" / "+rows.size())
                .setItems(labels,(d,n)->{
                    DealTriage.Finding f=rows.get(offset+n);
                    deal(run,f.deal,f.step,f.reason,f.subjectSeat);
                }).setNegativeButton("Закрыть",null);
        if(end<rows.size())dialog.setPositiveButton("Следующие",(d,n)->findingPage(run,category,rows,end));
        if(offset>0)dialog.setNeutralButton("Предыдущие",(d,n)->findingPage(run,category,rows,Math.max(0,offset-PAGE)));
        dialog.show();
    }

    private void triageSettings(AutomaticExperimentArchive.Run run) {
        ScrollView scroller=new ScrollView(this);
        LinearLayout form=column();form.setPadding(dp(16),0,dp(16),0);scroller.addView(form);
        form.setBackgroundColor(TableActivity.NAVY);
        int[] limits={10,30,50,100,10000},depths={128,512,1024};
        Spinner maximum=choose(form,"Лимит в категории",new String[]{"10","30","50","100","Все"},option(limits,settings.limit));
        Spinner depth=choose(form,"Раскладов на ход при углублении",new String[]{"128","512","1024"},option(depths,settings.deep));
        EditText tail=decimal(form,"Граница двух хвостов модели",settings.surprise);
        EditText regret=decimal(form,"Сожаление от (взятки)",settings.regret);
        EditText close=decimal(form,"Близкий выбор до (взятки)",settings.close);
        EditText suit=number(form,"Необычная длина масти от",Integer.toString(settings.suitLength),false);
        List<android.widget.CheckBox> choices=new ArrayList<>();
        for(DealTriage.Category c:DealTriage.Category.values()){
            android.widget.CheckBox item=new android.widget.CheckBox(this);
            item.setText(c.label);item.setTextColor(TableActivity.IVORY);item.setChecked(settings.categories.contains(c));
            item.setEnabled(c!=DealTriage.Category.ERROR&&c!=DealTriage.Category.BIDDING);
            form.addView(item);choices.add(item);
        }
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("Отбор раздач").setView(scroller)
                .setPositiveButton("Применить",null).setNegativeButton("Отмена",null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            try {
                EnumSet<DealTriage.Category> enabled=EnumSet.noneOf(DealTriage.Category.class);
                for(DealTriage.Category c:DealTriage.Category.values())if(choices.get(c.ordinal()).isChecked())enabled.add(c);
                settings=new DealTriage.Settings(enabled,limits[maximum.getSelectedItemPosition()],depths[depth.getSelectedItemPosition()],
                        Double.parseDouble(value(tail)),Double.parseDouble(value(regret)),Double.parseDouble(value(close)),
                        Integer.parseInt(value(suit)));
                dialog.dismiss();showRun(run);catalogue(run);
            } catch(IllegalArgumentException invalid){notice(invalid);}
        });
    }

    private static int option(int[] values,int chosen) {
        for(int i=0;i<values.length;i++)if(values[i]==chosen)return i;
        throw new IllegalArgumentException("Недоступный предел");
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
        if(report==null){message("Углублённый расчёт ещё не запускался.");return;}
        JSONArray rows=report.optJSONArray("rows");
        String[] actions=new String[rows.length()];
        int changed=0,errors=0;
        for(int i=0;i<rows.length();i++) {
            JSONObject row=rows.optJSONObject(i);
            boolean unstable=row.optBoolean("unstable");
            if(unstable)changed++;
            if(row.optString("status").equals("error"))errors++;
            actions[i]="№ "+(row.optInt("deal")+1)+" · ход "+(row.optInt("step")+1)+" · игрок "+(row.optInt("actor")+1)+
                    " · "+(unstable?"выбор изменился":row.optString("status"))+
                    "\nИсходное n="+row.optInt("originalWorlds")+" · углублённое n="+row.optString("actualWorlds","нет");
            if(row.has("selected"))actions[i]+=" · "+CardOrder.label(row.optInt("originalCard"))+" → "+CardOrder.label(row.optInt("selected"));
            if(row.has("diagnostic"))actions[i]+=" · "+row.optString("diagnostic");
        }
        LinearLayout box=panel(details);
        heading(box,"Углублённый анализ");
        label(box,state(report.optString("status"))+" · выбор изменился "+changed+" · ошибок "+errors+
                "\nПроверено опубликованных записей "+report.optInt("sourceNext")+
                " · позиций "+report.optInt("attempted")+" · повторов шаблона "+report.optInt("duplicatePatterns")+
                " · подтверждено "+report.optInt("completedAllocations")+" из зарезервированных "+report.optInt("allocationsReserved")+
                "\nТе же сведения и зерно. Выборки разной глубины могут пересекаться. Изменение выбора — наблюдение при смене глубины.");
        for(int i=0;i<actions.length;i++){
            JSONObject row=rows.optJSONObject(i);
            String reason=actions[i];
            button(box,reason,()->deal(run,row.optInt("deal"),row.optInt("step"),reason,-1),false);
        }
    }

    private void pickExport(byte[] bytes,String suggested) {
        EditText name=new EditText(this);
        name.setSingleLine(true);name.setText(suggested);name.setContentDescription("Имя файла");
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle("Имя JSON файла").setView(name)
                .setPositiveButton("Папка",null).setNegativeButton("Отмена",null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            try {
                exportName=PortableStorage.filename(value(name));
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
        byte[] bytes=exportBytes;String filename=exportName;exportBytes=null;exportName=null;
        if(result!=RESULT_OK||data==null||data.getData()==null||bytes==null)return;
        Uri dir=data.getData();
        task(()->new PortableStorage(this).publish(dir,filename,bytes),saved->message("Сохранено "+filename+"\n"+saved));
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

    private void notice(Throwable failure){message(failure.getMessage()==null?"Операция завершилась ошибкой":failure.getMessage());}
    private void message(String text){new AlertDialog.Builder(this).setMessage(text).setPositiveButton("Закрыть",null).show();}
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
    }

    private int dp(int value){return Math.round(value*getResources().getDisplayMetrics().density);}
    private static String value(EditText input){return input.getText().toString().trim();}
    private LinearLayout column(){LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);return l;}
    private LinearLayout panel(LinearLayout owner){
        LinearLayout box=column();box.setPadding(dp(14),dp(10),dp(14),dp(12));
        GradientDrawable bg=new GradientDrawable();bg.setColor(TableActivity.PANEL);bg.setCornerRadius(dp(12));box.setBackground(bg);
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.bottomMargin=dp(12);owner.addView(box,lp);return box;
    }
    private TextView label(LinearLayout owner,String text){
        TextView view=new TextView(this);view.setText(text);view.setTextColor(TableActivity.IVORY);view.setTextSize(15);
        view.setPadding(0,dp(5),0,dp(5));owner.addView(view);return view;
    }
    private void heading(LinearLayout owner,String text){
        TextView view=label(owner,text);view.setTypeface(Typeface.SERIF,Typeface.BOLD);view.setTextColor(TableActivity.GOLD);view.setTextSize(22);
    }
    private Button button(LinearLayout owner,String title,Runnable run,boolean primary){
        Button b=new Button(this);b.setText(title);b.setAllCaps(false);b.setSingleLine(false);
        b.setMinHeight(dp(48));b.setTextColor(TableActivity.IVORY);
        b.setBackgroundTintList(ColorStateList.valueOf(primary?0xff24634d:0xff30445d));
        owner.addView(b,new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,ViewGroup.LayoutParams.WRAP_CONTENT));
        b.setOnClickListener(v->run.run());return b;
    }
    private EditText number(LinearLayout owner,String title,String initial,boolean signed){
        TextView caption=label(owner,title);
        EditText field=new EditText(this);field.setId(android.view.View.generateViewId());caption.setLabelFor(field.getId());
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
        Spinner field=new Spinner(this);field.setId(android.view.View.generateViewId());caption.setLabelFor(field.getId());
        field.setContentDescription(title);
        ArrayAdapter<String> adapter=new ArrayAdapter<String>(this,android.R.layout.simple_spinner_item, Arrays.asList(names)){
            @Override public android.view.View getView(int index,android.view.View previous, ViewGroup parent){
                TextView text=(TextView)super.getView(index,previous,parent);
                text.setTextColor(TableActivity.GOLD);text.setSingleLine(false);
                return text;
            }
        };
        field.setMinimumHeight(dp(48));
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        field.setAdapter(adapter);field.setSelection(selected);owner.addView(field);return field;
    }
}
