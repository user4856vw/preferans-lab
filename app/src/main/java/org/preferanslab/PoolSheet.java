package org.preferanslab;

import android.view.Gravity;
import android.widget.*;
import org.json.*;

/** One ledger, two renderers. Classic sectors show cumulative dotted entries.
 * Tabular display uses totals and directed entries from the same ledger. */
final class PoolSheet {
    final TableActivity t;
    final LinearLayout root,body;
    boolean classic;
    PoolSheet(TableActivity table){
        t=table;classic=t.getSharedPreferences("table",0).getBoolean("classic_pool",true);
        root=t.vertical();root.setBackgroundColor(TableActivity.NAVY);
        root.setPadding(t.dp(10),t.dp(8),t.dp(10),t.dp(8));
        LinearLayout tabs=new LinearLayout(t);
        Button a=t.button("Классическая",()->switchView(true)),b=t.button("Таблица",()->switchView(false));
        a.setMinHeight(t.dp(44));b.setMinHeight(t.dp(44));tabs.addView(a,new LinearLayout.LayoutParams(0,-2,1));tabs.addView(b,new LinearLayout.LayoutParams(0,-2,1));root.addView(tabs);
        body=t.vertical();ScrollView scroll=new ScrollView(t);scroll.addView(body);root.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));build();
    }
    void switchView(boolean value){classic=value;t.getSharedPreferences("table",0).edit().putBoolean("classic_pool",value).apply();build();}
    void line(LinearLayout l,String text,int size,int color){
        TextView v=t.label(text,size,color);v.setSingleLine(false);v.setPadding(t.dp(5),t.dp(5),t.dp(5),t.dp(5));l.addView(v,new LinearLayout.LayoutParams(-1,-2));
    }
    String history(int seat,int field,int debtor){
        StringBuilder text=new StringBuilder();int total=0;
        try{
            for(int n=0;n<t.rounds.length();n++){
                PoolLedger.Entry e=PoolRecord.read(PoolRecord.effective(t.rounds.getJSONObject(n)));
                int d=field==0?e.mountain[seat]:field==1?e.pool[seat]:e.whists[seat][debtor];
                if(d!=0){total=Math.addExact(total,d);if(text.length()>0)text.append(' ');text.append(total).append('.');}
            }
        }catch(Exception e){return "Ошибка записи";}
        return text.length()==0?"—":text.toString();
    }
    LinearLayout sector(int seat){
        LinearLayout l=t.vertical();l.setBackground(t.bg(0xfffaf4e5,0xff86734d,4));
        int ink=0xff263547;
        line(l,t.player(seat),16,ink);
        line(l,"Гора: "+history(seat,0,0),14,ink);
        line(l,"Пуля: "+history(seat,1,0),14,ink);
        LinearLayout wh=new LinearLayout(t);
        for(int step:new int[]{2,1}){
            int debtor=(seat+step)%3;LinearLayout cell=t.vertical();
            cell.setBackground(t.bg(0xfff0e5cc,0xffb5a484,1));
            line(cell,"На "+t.player(debtor),12,ink);
            line(cell,history(seat,2,debtor),14,ink);
            wh.addView(cell,new LinearLayout.LayoutParams(0,-2,1));
        }l.addView(wh);return l;
    }
    void build(){
        body.removeAllViews();
        line(body,t.profileName()+" · Пуля до "+t.poolTarget+(t.profile==2?" · всего "+3L*t.poolTarget:""),15,TableActivity.GOLD);
        line(body,t.poolFinished()?"Пуля закрыта · окончательный расчёт":"Пуля открыта · текущий расчёт",14,TableActivity.IVORY);
        if(classic){
            // Paper-style fields around the central agreement; wrapping
            // prevents overlay or loss of long cumulative entries.
            LinearLayout top=new LinearLayout(t);
            for(int p:new int[]{1,2}){LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,-2,1);lp.setMargins(t.dp(2),t.dp(2),t.dp(2),t.dp(2));top.addView(sector(p),lp);}
            body.addView(top);
            TextView agreement=t.label("Договор · "+t.poolTarget+" · "+PoolLedger.poolRate(t.profile)+"/10",14,TableActivity.GOLD);
            agreement.setGravity(Gravity.CENTER);agreement.setPadding(0,t.dp(7),0,t.dp(7));body.addView(agreement);
            body.addView(sector(0),new LinearLayout.LayoutParams(-1,-2));
            line(body,"Запись: нарастающие итоги через точку. Висты — требования к указанному сопернику.",12,TableActivity.MUTED);
        }else{
            t.scoreRow(body,new String[]{"Игрок","Пуля","Гора","Висты ±"},true);
            for(int p=0;p<3;p++){
                long net=0;for(int k=0;k<3;k++)net+=(long)t.whists[p][k]-t.whists[k][p];
                t.scoreRow(body,new String[]{t.player(p),""+t.pool[p],""+t.mountain[p],(net>0?"+":"")+net},false);
            }
            line(body,"Висты: строка пишет на столбец",15,TableActivity.GOLD);
            t.scoreRow(body,new String[]{"",t.player(0),t.player(1),t.player(2)},true);
            for(int p=0;p<3;p++)t.scoreRow(body,new String[]{t.player(p),p==0?"—":""+t.whists[p][0],p==1?"—":""+t.whists[p][1],p==2?"—":""+t.whists[p][2]},false);
            line(body,"Запись по раздачам ("+t.rounds.length()+")",15,TableActivity.GOLD);
            t.scoreRow(body,new String[]{"Раздача","Пуля","Гора"},true);
            for(int i=t.rounds.length()-1;i>=0;i--){
                JSONObject row=t.rounds.optJSONObject(i);
                try{JSONObject a=PoolRecord.effective(row);
                    t.scoreRow(body,new String[]{row.optInt("number")+" · "+row.optString("contract"),t.triple(a.optJSONArray("pool")),t.triple(a.optJSONArray("mountain"))},false);
                }catch(JSONException invalid){line(body,"Ошибка записи",12,TableActivity.GOLD);}
            }
        }
        PoolLedger.Result r=PoolLedger.calculate(t.profile,t.currentLedger());
        line(body,t.poolFinished()?"Итог в вистах":"Если закончить сейчас (висты)",16,TableActivity.GOLD);
        t.scoreRow(body,new String[]{"Игрок","Пуля","Гора","Висты","Итог"},true);
        for(int i=0;i<3;i++)t.scoreRow(body,new String[]{t.player(i),PoolLedger.exact(r.pool3[i]),PoolLedger.exact(r.mountain3[i]),PoolLedger.exact(r.direct3[i]),PoolLedger.exact(r.total3[i])},false);
        line(body,"Взаиморасчёт: строка получает от столбца (+) или платит (−)",14,TableActivity.GOLD);
        t.scoreRow(body,new String[]{"",t.player(0),t.player(1),t.player(2)},true);
        for(int i=0;i<3;i++)t.scoreRow(body,new String[]{t.player(i),i==0?"—":PoolLedger.exact(r.pair3[i][0]),i==1?"—":PoolLedger.exact(r.pair3[i][1]),i==2?"—":PoolLedger.exact(r.pair3[i][2])},false);
        line(body,"Сумма итогов: 0. Доли виста сохраняются без округления.",12,TableActivity.MUTED);
    }
}
