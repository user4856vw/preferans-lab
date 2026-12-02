package org.preferanslab;

import android.app.Activity;
import android.content.pm.PackageInfo;
import android.graphics.Typeface;
import android.graphics.drawable.Drawable;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.*;
import java.io.IOException;
import java.io.InputStream;

/** Static, local-only About page. Does not initialize or query a solver. */
public final class AboutActivity extends Activity {
    private int dp(int x){return Math.round(x*getResources().getDisplayMetrics().density);}
    private String tr(String k,String d){return getSharedPreferences("words",0).getString(k,d);}
    private TextView line(String text,int sp,int color){
        TextView v=new TextView(this);v.setText(text);v.setTextSize(sp);v.setTextColor(color);
        v.setGravity(Gravity.CENTER);v.setPadding(0,dp(8),0,dp(8));return v;
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(0xff111e30);
        LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER_HORIZONTAL);l.setPadding(dp(24),dp(16),dp(24),dp(24));scroll.addView(l);setContentView(scroll);
        TextView title=line(tr("app_title","Лаборатория преферанса"),26,0xfffaf4e5);
        title.setTypeface(Typeface.SERIF,Typeface.BOLD);l.addView(title);
        ImageView art=new ImageView(this);art.setScaleType(ImageView.ScaleType.FIT_CENTER);
        art.setContentDescription("Профессор преферанса, семёрка бубен и диагностика движка");
        // Decode full illustration only when About is opened. Offline resource.
        Drawable drawing=null;
        try(InputStream in=getAssets().open("about_professor.webp")){drawing=Drawable.createFromStream(in,"about_professor.webp");}
        catch(IOException missing){android.util.Log.w("PreferansLab","Full About artwork unavailable; showing launcher mascot");}
        if(drawing!=null)art.setImageDrawable(drawing);else art.setImageResource(R.mipmap.ic_launcher);
        int size=Math.min(dp(320),Math.max(dp(1),getResources().getDisplayMetrics().widthPixels-dp(48)));
        l.addView(art,new LinearLayout.LayoutParams(size,size));
        TextView motto=line("«Хода нет, ходи с бубей»",19,0xffd9b477);motto.setTypeface(Typeface.SERIF,Typeface.ITALIC);l.addView(motto);
        l.addView(line("Розыгрыш · Анализ · Тренировка",16,0xfffaf4e5));
        String version="";try{PackageInfo p=getPackageManager().getPackageInfo(getPackageName(),0);version=p.versionName;}catch(Exception ignored){}
        l.addView(line("Preferans Lab · "+version,14,0xffb6c4d2));
        l.addView(line("Честная игра. Точный расчёт. Никаких лишних чудес.",15,0xffb6c4d2));
        Button back=new Button(this);back.setAllCaps(false);back.setText("‹ "+tr("menu","Меню"));
        l.addView(back);back.setOnClickListener(v->finish());
    }
}