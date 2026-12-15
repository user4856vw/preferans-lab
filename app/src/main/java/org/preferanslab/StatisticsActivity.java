package org.preferanslab;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.Locale;

/** One read-only entry point for personal, training and research records. */
public final class StatisticsActivity extends Activity {
    private String t(String ru,String en) { return LabUi.text(this,ru,en); }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        ScrollView scroll=LabUi.scroll(this);
        LinearLayout body=LabUi.column(this);
        int inset=LabUi.dp(this,16);
        body.setPadding(inset,inset,inset,inset);
        scroll.addView(body);
        setContentView(scroll);
        LabUi.heading(body,t("Статистика","Statistics"));
        TextView loading=LabUi.label(body,t("Чтение сохранённых данных…","Reading saved records…"),15,TableActivity.MUTED);
        new Thread(()->{
            try {
                JSONObject snapshot=StatisticsSnapshot.read(getApplicationContext());
                String json=snapshot.toString();
                runOnUiThread(()->{
                    if(isFinishing()||isDestroyed())return;
                    body.removeView(loading);
                    show(body,snapshot,json);
                    if(state!=null)scroll.post(()->scroll.scrollTo(0,state.getInt("scroll")));
                });
            } catch(Exception failure) {
                android.util.Log.w("PreferansLab","Cannot read statistics",failure);
                runOnUiThread(()->loading.setText(t("Не удалось прочитать статистику","Statistics could not be read")));
            }
        },"statistics-reader").start();
        scroll.setTag("statistics-scroll");
    }

    @Override protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        ScrollView scroll=findViewById(android.R.id.content).findViewWithTag("statistics-scroll");
        if(scroll!=null)out.putInt("scroll",scroll.getScrollY());
    }

    private void show(LinearLayout body,JSONObject snapshot,String json) {
        LinearLayout competitive=LabUi.panel(body);
        LabUi.heading(competitive,t("Игровой стол","Competitive table"));
        JSONArray groups=snapshot.optJSONArray("competitive");
        if(groups.length()==0)line(competitive,t("Нет учтённых раздач","No counted deals"));
        for(int i=0;i<groups.length();i++) {
            JSONObject row=groups.optJSONObject(i);
            String[] profiles={t("Сочи","Sochi"),t("Ростов","Rostov"),t("Ленинград","Leningrad")};
            String mean=row.isNull("meanTricks")?"—":String.format(Locale.ROOT,"%.2f",row.optDouble("meanTricks"));
            line(competitive,profiles[row.optInt("profile")]+" · "+name(row.optString("category"))+
                "\n"+t("Раздач","Deals")+" "+row.optLong("settled")+" · "+t("без розыгрыша","unplayed")+" "+row.optLong("unplayed")+
                "\n"+t("Сыграно контрактов","Contracts made")+" "+row.optLong("won")+"/"+row.optLong("declared")+
                " · "+t("чистых мизеров","zero-trick misères")+" "+row.optLong("clean")+"/"+row.optLong("misere")+
                "\n"+t("Защита","Defence")+" "+row.optLong("defended")+" · "+t("вист","whist")+" "+row.optLong("whisted")+
                " · "+t("распасы","passout")+" "+row.optLong("raspas")+
                "\n"+t("Среднее взяток","Mean tricks")+" "+mean+" (n="+row.optLong("played")+")"+
                "\n"+t("Пуля","Pool")+" "+row.optLong("pool")+" · "+t("гора","mountain")+" "+row.optLong("mountain")+
                " · "+t("висты ±","net whists")+" "+row.optLong("netWhists"));
        }
        if(snapshot.optInt("unidentifiedCurrentLedgerRows")>0)
            line(competitive,t("Старые строки текущей пули без идентификатора","Legacy rows in the current ledgers without identity")+
                " · "+snapshot.optInt("unidentifiedCurrentLedgerRows"));
        if(snapshot.optLong("unidentifiedRetiredLedgerRows")>0)
            line(competitive,t("Сохранённые строки завершённых пуль без идентификатора",
                    "Retained rows from closed pools without a deal identity")+" · "+snapshot.optLong("unidentifiedRetiredLedgerRows"));
        if(snapshot.optInt("unreadableRetiredLedgers")>0)
            line(competitive,t("Часть сохранённых исторических записей недоступна",
                    "Some retained historical records are unreadable")+" · "+snapshot.optInt("unreadableRetiredLedgers"));
        long warnings=(long)snapshot.optInt("unreadableIndexRows")+snapshot.optInt("unreadableLedgers")+snapshot.optInt("indexConflicts");
        if(warnings>0)line(competitive,t("Неполные или противоречивые записи","Incomplete or conflicting records")+" · "+warnings);

        LinearLayout training=LabUi.panel(body);
        LabUi.heading(training,t("Учебный стол","Training table"));
        JSONArray practice=snapshot.optJSONArray("training");
        if(practice.length()==0)line(training,t("Нет счётчиков тренировки","No training counters"));
        for(String visibility:new String[]{"closed","open","replay","unknown"}) {
            String metrics=metrics(practice,visibility);
            if(!metrics.isEmpty())line(training,name(visibility)+"\n"+metrics);
        }

        LinearLayout research=LabUi.panel(body);
        LabUi.heading(research,t("Лаборатория","Laboratory"));
        JSONObject archive=snapshot.optJSONObject("research");
        line(research,t("Сохранённые запуски, включая частичные","Saved runs, including partial runs"));
        LabUi.button(research,t("Парные эксперименты","Paired experiments")+" · "+archive.optInt("pairedRuns"),
                ()->startActivity(new Intent(this,PairedExperimentsActivity.class)),false);
        LabUi.button(research,t("Автоматические эксперименты","Automatic experiments")+" · "+(archive.isNull("automaticRuns")?"—":archive.optString("automaticRuns")),
                ()->startActivity(new Intent(this,AutomaticExperimentsActivity.class)),false);
        line(research,t("Импортированные пары","Imported paired records")+" · "+archive.optInt("importedPairedCapsules"));
        String historical=metrics(archive.optJSONArray("legacyCounters"),"unknown");
        if(!historical.isEmpty())line(research,t("Счётчики прежнего режима","Legacy experiment counters")+"\n"+historical);
        LabUi.button(body,t("Копировать JSON статистики","Copy statistics JSON"),()->{
            ClipboardManager clipboard=(ClipboardManager)getSystemService(CLIPBOARD_SERVICE);
            clipboard.setPrimaryClip(ClipData.newPlainText(StatisticsSnapshot.SCHEMA,json));
        },false);
    }

    private String metrics(JSONArray metrics,String visibility) {
        StringBuilder text=new StringBuilder();
        for(int i=0;i<metrics.length();i++){
            JSONObject row=metrics.optJSONObject(i);
            if(!visibility.equals(row.optString("visibility")))continue;
            if(text.length()>0)text.append('\n');
            text.append(name(row.optString("source")));
            if(!row.isNull("contract"))text.append(" · ").append(name(row.optString("contract")));
            if(!row.optString("method").equals("unknown"))text.append(" · ").append(name(row.optString("method")));
            text.append(" · ").append(name(row.optString("metric"))).append(' ').append(row.optLong("count"));
            if(row.has("perDeal")) {
                text.append(" · ").append(t("на раздачу ","per deal "));
                if(row.isNull("perDeal"))text.append("—");
                else text.append(String.format(Locale.ROOT,"%.2f",row.optDouble("perDeal")))
                    .append(" (n=").append(row.optLong("denominator")).append(')');
            }
        }
        return text.toString();
    }

    private void line(LinearLayout target,String text) {LabUi.label(target,text,16,TableActivity.IVORY);}

    private String name(String key) {
        switch(key) {
            case "manual":return t("Ручная игра","Manual");
            case "assisted":return t("С подсказками","Assisted");
            case "auto":return t("Авто","Automatic");
            case "open":return t("Открытые карты","Open cards");
            case "closed":return t("Закрытые карты","Closed cards");
            case "replay":case "hindsight":return t("Повтор / с учётом известных карт","Replay / hindsight");
            case "unknown":return t("Не классифицировано","Unclassified");
            case "training":case "table":return t("Розыгрыш","Play");
            case "practice_auction":return t("Торговля","Auction");
            case "pickup":return t("Прикуп","Talon");
            case "contract":return t("Контракт","Contract");
            case "raspas":return t("Распасы","Passout");
            case "0":return "♠";
            case "1":return "♥";
            case "2":return "♦";
            case "3":return "♣";
            case "4":return t("БК","NT");
            case "5":return t("Мизер","Misère");
            case "moves":return t("ходов","moves");
            case "sessions":return t("сеансов","sessions");
            case "rewinds":return t("возвратов","rewinds");
            case "analyses":return t("анализов","analyses");
            case "completed variations":return t("завершённых вариантов","completed variations");
            case "games":return t("раздач","deals");
            case "tricks":return t("взяток","tricks");
            case "success":return t("сыграно","made");
            case "zero":return t("без взяток","zero tricks");
            default:return key;
        }
    }
}
