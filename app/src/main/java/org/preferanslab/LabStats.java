package org.preferanslab;
import android.content.Context;
import android.content.SharedPreferences;
final class LabStats {
    private static SharedPreferences rounds(Context c){return c.getSharedPreferences("competitive_rounds_v1",Context.MODE_PRIVATE);}
    static synchronized void recordRound(Context c,org.json.JSONObject row){
        if(row==null||!row.has("id"))return; // Old ledger rows lack sufficient provenance.
        String id=row.optInt("profile")+":"+row.optString("id");SharedPreferences p=rounds(c);
        if(!p.contains(id))p.edit().putString(id,row.toString()).commit();
    }
    static String competitiveReport(Context c){
        // Derive from unique settled-round records, not increments on Activity reopen.
        StringBuilder b=new StringBuilder("Игровой стол · статистика\n");
        for(int profile=0;profile<3;profile++)for(String category:new String[]{"manual","assisted","auto"}){
            int n=0,decl=0,won=0,mis=0,clean=0,def=0,whist=0,raspas=0,unplayed=0,ownTricks=0,played=0;long pool=0,heap=0,net=0;
            for(Object item:rounds(c).getAll().values())try{
                org.json.JSONObject r=new org.json.JSONObject((String)item);
                if(r.optInt("profile")!=profile||!category.equals(r.optString("category")))continue;
                n++;int d=r.getInt("declarer"),bid=r.getInt("bid");boolean skip=r.optBoolean("unplayed");
                org.json.JSONArray t=r.getJSONArray("tricks");int own=t.getInt(0);
                if(skip)unplayed++;else{played++;ownTricks+=own;}
                if(d<0)raspas++;else if(d==0){decl++;boolean m=bid==15;int level=6+(bid-(bid>15?1:0))/5;
                    if(m){mis++;if(own==0)clean++;}if(skip||(m?own==0:own>=level))won++;
                }else{def++;if((r.optInt("whistMask")&1)!=0)whist++;}
                org.json.JSONObject l=r.getJSONObject("settlement");pool+=l.getJSONArray("pool").getInt(0);heap+=l.getJSONArray("mountain").getInt(0);
                org.json.JSONArray w=l.getJSONArray("whists");for(int i=1;i<3;i++)net+=w.getJSONArray(0).getInt(i)-w.getJSONArray(i).getInt(0);
            }catch(Exception ignored){}
            if(n==0)continue;
            b.append("\n").append(new String[]{"Сочи","Ростов","Ленинград"}[profile]).append(" · ").append(category.equals("manual")?"Ручная игра":category.equals("assisted")?"С подсказками":"Авто").append("\n")
                .append("Раздач: ").append(n).append("; без розыгрыша: ").append(unplayed).append("\n")
                .append("Игр: ").append(decl).append("; сыграно: ").append(won).append("\n")
                .append("Мизеров: ").append(mis).append("; чистых: ").append(clean).append("\n")
                .append("Защита: ").append(def).append("; вист: ").append(whist).append("; распасы: ").append(raspas).append("\n")
                .append("Среднее взяток (розыгрыш): ").append(played==0?"—":String.format(java.util.Locale.ROOT,"%.2f",ownTricks/(double)played)).append("\n")
                .append("Пуля: ").append(pool).append("; гора: ").append(heap).append("; висты ±: ").append(net).append("\n");
        }
        return b.toString();
    }

    private static SharedPreferences prefs(Context c){return c.getSharedPreferences("cardplay_stats_v1",Context.MODE_PRIVATE);}
    static synchronized void increment(Context c,String key){SharedPreferences p=prefs(c);p.edit().putLong(key,p.getLong(key,0)+1).apply();}
    static synchronized void trainingOnce(Context c,String identity,String key){
        SharedPreferences p=prefs(c);
        String seen="training/study/"+identity;
        if(!p.contains(seen))p.edit().putBoolean(seen,true).putLong(key,p.getLong(key,0)+1L).commit();
    }
    static synchronized void completed(Context c,int mode,int taken){
        SharedPreferences p=prefs(c);String k="auto/results/"+mode+"/";
        p.edit().putLong(k+"games",p.getLong(k+"games",0)+1).putLong(k+"tricks",p.getLong(k+"tricks",0)+taken).putLong(k+"zero",p.getLong(k+"zero",0)+(taken==0?1:0)).apply();
    }
    static synchronized void tableCompleted(Context c,int mode,int level,int taken,String category){
        SharedPreferences p=prefs(c);String k="table/"+(category+"/")+mode+"/";
        boolean success=mode==5?taken==0:taken>=level;
        p.edit().putLong(k+"games",p.getLong(k+"games",0)+1).putLong(k+"tricks",p.getLong(k+"tricks",0)+taken).putLong(k+"success",p.getLong(k+"success",0)+(success?1:0)).apply();
    }
    static synchronized void practiceAuctionCompleted(Context c,boolean raspas,int taken,String category){
        SharedPreferences p=prefs(c);String k="practice_auction/"+category+"/"+(raspas?"raspas":"contract")+"/";
        p.edit().putLong(k+"games",p.getLong(k+"games",0)+1).putLong(k+"tricks",p.getLong(k+"tricks",0)+taken).apply();
    }
    static synchronized boolean trainingAuctionCompleted(Context c,String study,boolean raspas,int taken,String category){
        SharedPreferences p=prefs(c);
        String counted="practice_auction/completed/"+study;
        if(p.contains(counted))return true;
        String k="practice_auction/"+category+"/"+(raspas?"raspas":"contract")+"/";
        return p.edit().putBoolean(counted,true).putLong(k+"games",p.getLong(k+"games",0)+1)
                .putLong(k+"tricks",p.getLong(k+"tricks",0)+taken).commit();
    }
    static String report(Context c){
        SharedPreferences p=prefs(c);StringBuilder b=new StringBuilder("TRAINING / AUTO (not competitive results)\n");
        for(String group:new String[]{"training/open/","training/closed/","auto/"}){
            b.append("\n").append(group).append("\n");
            for(String k:new String[]{"sessions","moves","rewinds","analyses","completed variations"})b.append(k).append(": ").append(p.getLong(group+k,0)).append('\n');
        }
        for(int i=0;i<6;i++){String k="auto/results/"+i+"/";long n=p.getLong(k+"games",0);if(n==0)continue;
            b.append("\n").append(new String[]{"Spades","Hearts","Diamonds","Clubs","No trump","Misère"}[i]).append(": ").append(n).append(" deals; mean declarer tricks ").append(String.format(java.util.Locale.ROOT,"%.2f",p.getLong(k+"tricks",0)/(double)n));
            if(i==5)b.append(String.format(java.util.Locale.ROOT,"; zero rate %.1f%%",100.0*p.getLong(k+"zero",0)/n));
        }for(String type:new String[]{"manual","auto","assisted","replay","open_manual","open_auto","open_assisted","open_replay"})for(int i=0;i<6;i++){
            String k="table/"+type+"/"+i+"/";long n=p.getLong(k+"games",0);if(n==0)continue;
            b.append("\n").append(type.startsWith("open_")?"Открытые карты · ":"").append(type.endsWith("auto")?"Авто":type.endsWith("assisted")?"С подсказками":type.endsWith("replay")?"Повтор":"Ручная игра").append(" · ").append(new String[]{"♠","♥","♦","♣","БК","Мизер"}[i]).append(": ").append(n).append(" раздач; сыграно ").append(p.getLong(k+"success",0)).append("; среднее число взяток ").append(String.format(java.util.Locale.ROOT,"%.2f",p.getLong(k+"tricks",0)/(double)n));
        }
        for(String category:new String[]{"manual","auto","assisted","replay","open_manual","open_auto","open_assisted","hindsight"})for(String type:new String[]{"raspas","contract"}){
            String k="practice_auction/"+category+"/"+type+"/";long n=p.getLong(k+"games",0);if(n==0)continue;
            b.append("\n").append(type.equals("raspas")?"Учебные распасы":"Учебная торговля").append(" · ").append(category).append(": ").append(n).append("; среднее число взяток ").append(String.format(java.util.Locale.ROOT,"%.2f",p.getLong(k+"tricks",0)/(double)n));
        }
        return b.toString();
    }
}
