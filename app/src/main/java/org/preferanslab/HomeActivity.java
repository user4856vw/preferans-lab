package org.preferanslab;
import android.app.*;
import android.content.*;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.*;
public final class HomeActivity extends Activity {
    static final String PREVIEW_NOTE=BuildConfig.VERSION_NAME+" · Сочи, Ростов, Ленинград. Отдельные записи и статистика; окончательный расчёт пули в разработке.";
    private AlertDialog settingsDialog;
    int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    String tr(String k,String d){return LabTranslations.word(this,k,d);}
    void add(LinearLayout l,String text,Runnable action){
        LabUi.button(l,text,action,false).setMinHeight(dp(55));
    }
    void practiceMenu(){
        new AlertDialog.Builder(this).setTitle(tr("practice_table","Учебный стол"))
            .setItems(new String[]{tr("practice_closed","Закрытые карты · обычная тренировка"),
                tr("practice_open","Открытые карты · точный расчёт"),
                tr("practice_extra","Дополнительные упражнения (переходный режим)"),
                tr("auto_home_legacy","Автоматические эксперименты · прежний режим"),tr("training_sources","Источники и редактор")},(d,i)->{
                if(i<2)startActivity(new Intent(this,TableActivity.class).putExtra("competitive",false).putExtra(TableActivity.OPEN_TRAINING,i==1));
                else if(i==4)startActivity(new Intent(this,TrainingSetupActivity.class));
                else startActivity(new Intent(this,TrainingActivity.class).putExtra("auto",i==3));
            }).setNegativeButton(tr("cancel","Отмена"),null).show();
    }
    void laboratory(){
        new AlertDialog.Builder(this).setTitle(tr("laboratory","Лаборатория"))
            .setItems(new String[]{tr("device_resources","Устройство и нагрузка"),
                tr("engine_diagnostics","Диагностика движка"),tr("research","Исследовательская консоль"),
                tr("auto_home","Автоматические эксперименты"),tr("paired_experiments","Парные эксперименты")},(d,i)->{
                if(i==0)new AlertDialog.Builder(this).setTitle(tr("device_resources","Устройство и нагрузка"))
                    .setMessage(LabApplication.resources.read().report()).setPositiveButton(tr("close","Закрыть"),null).show();
                else if(i==3)startActivity(new Intent(this,AutomaticExperimentsActivity.class));
                else if(i==4)startActivity(new Intent(this,PairedExperimentsActivity.class));
                else startActivity(new Intent(this,i==1?EngineDiagnosticsActivity.class:MainActivity.class));
            }).setNegativeButton(tr("cancel","Отмена"),null).show();
    }
    @Override protected void onActivityResult(int request,int result,Intent data){super.onActivityResult(request,result,data);if(request==1&&result==RESULT_OK)recreate();}
    void settings(){
        if(settingsDialog!=null&&settingsDialog.isShowing())return;
        settingsDialog=TableSettingsDialog.show(this,0,()->{});
        settingsDialog.setOnDismissListener(d->settingsDialog=null);
    }
    @Override protected void onDestroy(){
        if(settingsDialog!=null)settingsDialog.dismiss();
        super.onDestroy();
    }
    @Override public void onCreate(Bundle b){
        super.onCreate(b);ScrollView sc=LabUi.scroll(this);
        LinearLayout l=new LinearLayout(this);l.setOrientation(1);l.setPadding(dp(24),dp(32),dp(24),dp(24));l.setGravity(Gravity.CENTER_HORIZONTAL);sc.addView(l);setContentView(sc);
        ImageButton logo=new ImageButton(this);
        logo.setImageResource(R.mipmap.ic_launcher);logo.setScaleType(ImageView.ScaleType.FIT_CENTER);
        logo.setBackgroundColor(Color.TRANSPARENT);logo.setPadding(0,0,0,0);
        logo.setContentDescription(tr("about","О программе"));logo.setTooltipText(tr("about","О программе"));
        l.addView(logo,new LinearLayout.LayoutParams(dp(78),dp(78)));
        logo.setOnClickListener(v->startActivity(new Intent(this,AboutActivity.class)));
        TextView title=new TextView(this);title.setText(tr("app_title","Лаборатория преферанса"));title.setTypeface(Typeface.SERIF,Typeface.BOLD);title.setGravity(Gravity.CENTER);title.setTextSize(26);title.setTextColor(0xfffaf4e5);l.addView(title);
        TextView sub=new TextView(this);sub.setText(tr("app_subtitle","Розыгрыш · Анализ · Тренировка"));sub.setTextColor(0xffb6c4d2);sub.setTextSize(15);l.addView(sub);
        add(l,tr("play_table","Игровой стол"),()->new AlertDialog.Builder(this).setTitle(tr("choose_profile","Конвенция")).setItems(new String[]{tr("sochi","Сочи"),tr("rostov","Ростов"),tr("leningrad","Ленинград")},(d,i)->startActivity(new Intent(this,TableActivity.class).putExtra("competitive",true).putExtra("profile",i))).show());
        add(l,tr("practice_table","Учебный стол"),this::practiceMenu);
        add(l,tr("archive","Архив раздач"),()->startActivity(new Intent(this,DealArchiveActivity.class)));
        add(l,tr("stats","Статистика"),()->startActivity(new Intent(this,StatisticsActivity.class)));
        add(l,tr("laboratory","Лаборатория"),this::laboratory);
        add(l,tr("settings","Настройки"),this::settings);
        add(l,tr("words","Язык и термины"),()->startActivityForResult(new Intent(this,WordsActivity.class),1));
        TextView note=new TextView(this);note.setText(tr("preview_note",LabUi.text(this,PREVIEW_NOTE,
                BuildConfig.VERSION_NAME+" · Sochi, Rostov and Leningrad. Separate ledgers and statistics. Final pool settlement is in development.")));note.setTextColor(0xffaebccc);note.setPadding(0,dp(15),0,0);l.addView(note);
    }
}
