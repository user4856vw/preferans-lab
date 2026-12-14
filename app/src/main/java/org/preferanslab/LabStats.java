package org.preferanslab;
import android.content.Context;
import android.content.SharedPreferences;
final class LabStats {
    static final String ROUNDS = "competitive_rounds_v1";
    static final String TRAINING = "cardplay_stats_v1";
    private static SharedPreferences rounds(Context c){return c.getSharedPreferences(ROUNDS,Context.MODE_PRIVATE);}

    static boolean recordRound(Context c, org.json.JSONObject row) {
        return recordRounds(c, new org.json.JSONArray().put(row));
    }

    static synchronized boolean recordRounds(Context c, org.json.JSONArray rows) {
        SharedPreferences store=rounds(c);
        SharedPreferences.Editor transaction=store.edit();
        boolean changed=false;
        try {
            for(int i=0;i<rows.length();i++) {
                org.json.JSONObject row=rows.getJSONObject(i);
                if(!row.has("id")) continue; // History predating stable deal identities.
                String key=StatisticsSnapshot.roundKey(row);
                String raw=row.toString();
                if(store.contains(key)) {
                    if(!raw.equals(store.getString(key,null))) return false;
                } else {
                    transaction.putString(key,raw);
                    changed=true;
                }
            }
        } catch(org.json.JSONException|ClassCastException invalid) {
            return false;
        }
        return !changed||transaction.commit();
    }

    private static SharedPreferences prefs(Context c){return c.getSharedPreferences(TRAINING,Context.MODE_PRIVATE);}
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
}
