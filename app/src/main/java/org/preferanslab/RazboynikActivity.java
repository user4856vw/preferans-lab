package org.preferanslab;

import android.app.Activity;
import android.os.Bundle;
import android.widget.*;
import android.view.View;
import android.graphics.Color;
import android.graphics.Typeface;
import org.json.*;

public final class RazboynikActivity extends Activity {
    static {System.loadLibrary("preferans_jni");}
    static native String programmeNative(int format,int first,int slot);
    static final String[] FORMATS={"Малый · втроём","Малый · вдвоём","Полный · вдвоём"};
    static final String[] SUITS={"♠","♣","♦","♥","БК"};
    int format=0,slot=-1;
    LinearLayout root,content; TextView summary;
    int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    String tr(String k,String d){return getSharedPreferences("words",0).getString(k,d);}
    String contract(int id){
        if(id==15)return tr("misere","Мизер");
        int z=id-(id>15?1:0),level=6+z/5;
        if(format!=2&&level>6)return level+" · "+tr("raz_suit_later","масть после прикупа");
        return level+" "+SUITS[z%5];
    }
    TextView label(String t,int size){TextView v=new TextView(this);v.setText(t);v.setTextSize(size);v.setTextColor(0xfffaf4e5);v.setPadding(0,dp(6),0,dp(6));return v;}
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        if(b!=null){format=b.getInt("format",0);slot=b.getInt("slot",-1);}
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(0xff111e30);
        root=new LinearLayout(this);root.setOrientation(1);root.setPadding(dp(20),dp(14),dp(20),dp(18));scroll.addView(root);setContentView(scroll);
        TextView title=label(tr("razboynik","Разбойник"),25);title.setTypeface(Typeface.SERIF,Typeface.BOLD);root.addView(title);
        root.addView(label(tr("raz_preview","Предварительная версия: программа заказов. Розыгрыш и расчёт пока не подключены."),14));
        Spinner select=new Spinner(this);
        ArrayAdapter<String> adapter=new ArrayAdapter<>(this,android.R.layout.simple_spinner_item,FORMATS);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        select.setAdapter(adapter);select.setBackgroundColor(0xffd9b477);root.addView(select);
        select.setSelection(format);
        summary=label("",15);root.addView(summary);content=new LinearLayout(this);content.setOrientation(1);root.addView(content);
        select.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> p,View v,int pos,long id){if(format!=pos){format=pos;slot=-1;}render();}
            public void onNothingSelected(AdapterView<?> p){}
        });
        render();
        Button close=new Button(this);close.setText(tr("close","Закрыть"));close.setOnClickListener(v->finish());root.addView(close);
    }
    @Override protected void onSaveInstanceState(Bundle b){super.onSaveInstanceState(b);b.putInt("format",format);b.putInt("slot",slot);}
    void render(){
        content.removeAllViews();
        try{
            JSONObject data=new JSONObject(programmeNative(format,0,slot));
            JSONArray all=data.getJSONArray("remaining"),counts=all.getJSONArray(0),choices=data.getJSONArray("choices");
            int per=0;for(int i=0;i<counts.length();i++)per+=counts.getInt(i);
            summary.setText(all.length()+" "+tr("raz_players","игрока")+" · "+per+" "+tr("raz_each","заказов каждому")+" · "+(per*all.length())+" "+tr("raz_deals","сдач")+"\n"+(format==0?tr("raz_closed","Оба защитника вистуют втёмную."):tr("raz_dummy","Болван на первой руке, заказ на второй, вист всветлую.")));
            // A reservation does not mark a game completed; no fake score.
            for(int j=0;j<choices.length();j++){
                final int id=choices.getInt(j);
                Button button=new Button(this);button.setAllCaps(false);button.setText(contract(id)+"  ·  "+counts.getInt(id));
                button.setContentDescription(contract(id));
                button.setEnabled(slot==-1||slot==id);
                if(slot==id)button.setBackgroundColor(0xffd9b477);
                button.setOnClickListener(v->{slot=id;render();});content.addView(button);
            }
            if(slot>=0){
                content.addView(label(tr("raz_selected","Выбран заказ")+": "+contract(slot)+"\n"+tr("raz_reserved","Проверка выбора пройдена. Заказ ещё не списан; нужен завершённый розыгрыш."),14));
                Button reset=new Button(this);reset.setText(tr("raz_cancel","Отменить выбор"));reset.setOnClickListener(v->{slot=-1;render();});content.addView(reset);
            }
        }catch(Exception e){summary.setText(tr("error","Ошибка")+": "+e.getMessage());}
    }
}
