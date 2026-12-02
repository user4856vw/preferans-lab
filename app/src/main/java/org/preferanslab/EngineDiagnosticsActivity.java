package org.preferanslab;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.pm.PackageInfo;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.Gravity;
import android.widget.*;
import java.util.Locale;

public final class EngineDiagnosticsActivity extends Activity {
    static native long[] nativeSnapshot();
    static native String nativeRevision();
    private final Handler timer=new Handler(Looper.getMainLooper());
    private static final long REFRESH_MS=1000; // display cadence, not solver tuning
    private TextView status,report;
    private long[] last;
    private long lastAt;
    private String revision="unknown",version="unknown";
    private boolean active;
    private final Runnable tick=new Runnable(){
        @Override public void run(){if(!active)return;refresh();timer.postDelayed(this,REFRESH_MS);}
    };
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private String tr(String k,String d){return getSharedPreferences("words",0).getString(k,d);}
    private TextView text(String value,int sp,int color){
        TextView t=new TextView(this);t.setText(value);t.setTextSize(sp);t.setTextColor(color);t.setPadding(0,dp(6),0,dp(6));return t;
    }
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        try{revision=nativeRevision();}catch(LinkageError ignored){}
        try{PackageInfo p=getPackageManager().getPackageInfo(getPackageName(),0);version=p.versionName;}catch(Exception ignored){}
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(0xff111e30);
        LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);l.setPadding(dp(20),dp(24),dp(20),dp(24));scroll.addView(l);setContentView(scroll);
        TextView title=text(tr("engine_diagnostics","Диагностика движка"),23,0xfffaf4e5);title.setTypeface(Typeface.SERIF,Typeface.BOLD);l.addView(title);
        status=text("Ожидание данных…",14,0xffd9b477);l.addView(status);
        report=text("",16,0xfffaf4e5);report.setTextIsSelectable(true);l.addView(report);
        TextView scope=text("Счётчики относятся к точному решателю контрактов и мизера, не к распасовке. Чтение не запускает расчёт и не сбрасывает счётчики. Данные локальны.",14,0xffb6c4d2);l.addView(scope);
        Button copy=new Button(this);copy.setAllCaps(false);copy.setText("Копировать отчёт");l.addView(copy);
        copy.setOnClickListener(v->{ClipboardManager cb=(ClipboardManager)getSystemService(Context.CLIPBOARD_SERVICE);
            if(cb!=null)cb.setPrimaryClip(ClipData.newPlainText("Preferans Lab diagnostics",status.getText()+"\n"+report.getText()));});
        Button back=new Button(this);back.setAllCaps(false);back.setText("‹ "+tr("menu","Меню"));l.addView(back);back.setOnClickListener(v->finish());
    }
    @Override protected void onResume(){super.onResume();active=true;timer.removeCallbacks(tick);tick.run();}
    @Override protected void onPause(){active=false;timer.removeCallbacks(tick);super.onPause();}
    private static String num(long x){return String.format(Locale.ROOT,"%,d",x);}
    private void database(StringBuilder s,int depth,int idx){
        String error=LabApplication.endgameLoadError(depth);
        s.append("База на ").append(depth).append(" карты\n");
        if(last!=null&&last[idx]!=0){
            s.append("Загружена · ").append(num(last[idx+1])).append(" значений\n");
            s.append("Попадания: ").append(num(last[idx+2])).append("\nПромахи: ").append(num(last[idx+3])).append('\n');
        }else if(error!=null){
            s.append("Ошибка загрузки: ").append(error).append("\nРезерв: точный рекурсивный поиск\n");
        }else if(!LabApplication.endgamesLoadFinished()){
            s.append(last==null?"Статус ещё не получен; загрузка продолжается\n":"Загрузка не завершена\n");
        }else if(last==null){
            s.append("Статус ещё не получен\n");
        }else{
            s.append("Не загружена · точный рекурсивный поиск\n");
        }
        s.append('\n');
    }
    private void refresh(){
        long[] now=null;boolean error=false;
        try{now=nativeSnapshot();if(now!=null&&(now.length!=12||now[0]!=1)){now=null;error=true;}}
        catch(RuntimeException|LinkageError e){error=true;}
        long time=SystemClock.elapsedRealtime();
        if(now!=null){last=now;lastAt=time;}
        String age=last==null?"нет снимка":String.format(Locale.ROOT,"снимок %.1f с назад",(time-lastAt)/1000.);
        status.setText(error?"Диагностика недоступна · "+age:now==null?"Движок занят · "+age:"Текущий снимок · обновление 1 с");
        StringBuilder s=new StringBuilder("Версия APK: ").append(version).append("\nРевизия при сборке: ").append(revision).append("\n\n");
        database(s,3,4);database(s,4,8);
        if(last!=null){
            s.append("Точный решатель\nВычисления корневых позиций: ").append(num(last[1]))
                .append("\nПопадания в корневой кэш: ").append(num(last[2]));
            double total=(double)last[1]+last[2];
            s.append("\nДоля попаданий: ").append(total==0?"—":String.format(Locale.ROOT,"%.2f %%",100*last[2]/total));
            s.append("\nРазмер TT одного решателя: ").append(String.format(Locale.ROOT,"%.2f МиБ",last[3]/1048576.));
        }else s.append("Счётчики ещё не получены");
        s.append("\n\nКорневые счётчики: с последнего сброса (обычно запуск процесса). Базы: с момента загрузки экземпляра.");
        report.setText(s.toString());
    }
}
