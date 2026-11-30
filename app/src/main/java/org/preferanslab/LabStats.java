package org.preferanslab;
import android.content.Context;
import android.content.SharedPreferences;
final class LabStats {
    private static SharedPreferences prefs(Context c){return c.getSharedPreferences("cardplay_stats_v1",Context.MODE_PRIVATE);}
    static synchronized void increment(Context c,String key){SharedPreferences p=prefs(c);p.edit().putLong(key,p.getLong(key,0)+1).apply();}
    static synchronized void completed(Context c,int mode,int taken){
        SharedPreferences p=prefs(c);String k="auto/results/"+mode+"/";
        p.edit().putLong(k+"games",p.getLong(k+"games",0)+1).putLong(k+"tricks",p.getLong(k+"tricks",0)+taken).putLong(k+"zero",p.getLong(k+"zero",0)+(taken==0?1:0)).apply();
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
        }return b.toString();
    }
}
