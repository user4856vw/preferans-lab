package org.preferanslab;
import android.app.*;
import android.content.*;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.*;
public final class HomeActivity extends Activity {
    int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    String tr(String k,String d){return getSharedPreferences("words",0).getString(k,d);}
    void add(LinearLayout l,String text,Runnable action){
        Button b=new Button(this);b.setAllCaps(false);b.setText(text);b.setTextColor(0xfffaf4e5);b.setTextSize(17);
        GradientDrawable bg=new GradientDrawable();bg.setColor(0xff21334b);bg.setStroke(dp(1),0xff8e7650);bg.setCornerRadius(dp(12));b.setBackground(bg);
        // Text determines the height; 55dp is a minimum, not a clipping boundary.
        b.setSingleLine(false);b.setMaxLines(Integer.MAX_VALUE);b.setEllipsize(null);
        b.setMinHeight(dp(55));b.setMinimumHeight(dp(55));b.setPadding(dp(16),dp(10),dp(16),dp(10));
        b.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.setMargins(0,dp(8),0,0);l.addView(b,p);b.setOnClickListener(v->action.run());
    }
    @Override protected void onActivityResult(int request,int result,Intent data){super.onActivityResult(request,result,data);if(request==1&&result==RESULT_OK)recreate();}
    @Override public void onCreate(Bundle b){
        super.onCreate(b);ScrollView sc=new ScrollView(this);sc.setFillViewport(true);sc.setBackgroundColor(0xff111e30);
        LinearLayout l=new LinearLayout(this);l.setOrientation(1);l.setPadding(dp(24),dp(32),dp(24),dp(24));l.setGravity(Gravity.CENTER_HORIZONTAL);sc.addView(l);setContentView(sc);
        ImageButton logo=new ImageButton(this);
        logo.setImageResource(R.mipmap.ic_launcher);logo.setScaleType(ImageView.ScaleType.FIT_CENTER);
        logo.setBackgroundColor(Color.TRANSPARENT);logo.setPadding(0,0,0,0);
        logo.setContentDescription(tr("about","О программе"));logo.setTooltipText(tr("about","О программе"));
        l.addView(logo,new LinearLayout.LayoutParams(dp(78),dp(78)));
        logo.setOnClickListener(v->startActivity(new Intent(this,AboutActivity.class)));
        TextView title=new TextView(this);title.setText(tr("app_title","Лаборатория преферанса"));title.setTypeface(Typeface.SERIF,Typeface.BOLD);title.setGravity(Gravity.CENTER);title.setTextSize(26);title.setTextColor(0xfffaf4e5);l.addView(title);
        TextView sub=new TextView(this);sub.setText(tr("app_subtitle","Розыгрыш · Анализ · Тренировка"));sub.setTextColor(0xffb6c4d2);sub.setTextSize(15);l.addView(sub);
        add(l,tr("play_table","Игровой стол"),()->new AlertDialog.Builder(this).setTitle(tr("choose_profile","Конвенция")).setItems(new String[]{tr("sochi","Сочи"),tr("rostov","Ростов"),tr("leningrad","Ленинград"),tr("razboynik","Разбойник")},(d,i)->{if(i==3)startActivity(new Intent(this,RazboynikActivity.class));else startActivity(new Intent(this,TableActivity.class).putExtra("competitive",true).putExtra("profile",i));}).show());
        add(l,tr("practice_table","Учебный стол"),()->startActivity(new Intent(this,TableActivity.class).putExtra("competitive",false)));
        add(l,tr("training","Тренировка с открытыми и закрытыми картами"),()->startActivity(new Intent(this,TrainingActivity.class)));
        add(l,tr("auto_home","Автоматические эксперименты"),()->startActivity(new Intent(this,TrainingActivity.class).putExtra("auto",true)));
        add(l,tr("stats","Статистика"),()->new AlertDialog.Builder(this).setTitle(tr("stats","Статистика")).setMessage(LabStats.competitiveReport(this)+"\n\n"+LabStats.report(this)).setPositiveButton(tr("close","Закрыть"),null).show());
        add(l,tr("device_resources","Устройство и нагрузка"),()->new AlertDialog.Builder(this).setTitle(tr("device_resources","Устройство и нагрузка")).setMessage(LabApplication.resources.read().report()).setPositiveButton(tr("close","Закрыть"),null).show());
        add(l,tr("engine_diagnostics","Диагностика движка"),()->startActivity(new Intent(this,EngineDiagnosticsActivity.class)));
        add(l,tr("words","Язык и термины"),()->startActivityForResult(new Intent(this,WordsActivity.class),1));
        add(l,tr("research","Исследовательская консоль"),()->startActivity(new Intent(this,MainActivity.class)));
        TextView note=new TextView(this);note.setText(tr("preview_note","0.4.2 · Сочи, Ростов, Ленинград. Отдельные записи и статистика; окончательный расчёт пули в разработке."));note.setTextColor(0xffaebccc);note.setPadding(0,dp(15),0,0);l.addView(note);
    }
}
