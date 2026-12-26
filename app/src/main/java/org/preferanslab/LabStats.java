package org.preferanslab;
import android.content.Context;
import android.content.SharedPreferences;
import android.util.Log;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.LinkedHashMap;
import java.util.Map;

final class LabStats {
    static final String ROUNDS = "competitive_rounds_v1";
    static final String TRAINING = "cardplay_stats_v1";
    private static SharedPreferences rounds(Context c){return c.getSharedPreferences(ROUNDS,Context.MODE_PRIVATE);}

    static boolean recordRound(Context c, JSONObject row) {
        return recordRounds(c, new JSONArray().put(row));
    }

    static synchronized boolean recordRounds(Context c, JSONArray rows) {
        SharedPreferences store=rounds(c);
        Map<String,?> before=store.getAll();
        Map<String,String> staged=new LinkedHashMap<>();
        try {
            for(int i=0;i<rows.length();i++) {
                JSONObject row=rows.getJSONObject(i);
                if(!row.has("id"))continue; // The index only represents stable deal identities.
                String key=StatisticsSnapshot.roundKey(row);
                SessionSnapshot.validateRawRound(row,row.getInt("profile"),null);
                String raw=row.toString();
                if(before.containsKey(key)) {
                    if(!raw.equals(before.get(key)))return false;
                } else {
                    String pending=staged.putIfAbsent(key,raw);
                    if(pending!=null&&!pending.equals(raw))return false;
                }
            }
        } catch(JSONException invalid) {
            return false;
        }
        return publishStrings(store,before,staged);
    }

    /**
     * Call under the LabStats lock. An unsuccessful Android commit can have
     * already updated the process cache. Restore the exact touched values so
     * a retry cannot mistake an uncommitted entry for a durable one.
     */
    static boolean publishStrings(SharedPreferences store,Map<String,?> before,Map<String,String> changes) {
        if(changes.isEmpty())return true;
        SharedPreferences.Editor transaction=store.edit(), rollback=store.edit();
        for(Map.Entry<String,String> change:changes.entrySet()) {
            String key=change.getKey();
            Object old=before.get(key);
            if(old!=null&&!(old instanceof String))return false;
            if(old==null)rollback.remove(key);else rollback.putString(key,(String)old);
            String value=change.getValue();
            if(value==null)transaction.remove(key);else transaction.putString(key,value);
        }
        try {
            if(transaction.commit())return true;
        } catch(RuntimeException failure) {
            Log.w("PreferansLab","Preference write was not confirmed",failure);
        }
        try {
            if(!rollback.commit())Log.w("PreferansLab","Preference rollback was not confirmed on disk");
        } catch(RuntimeException failure) {
            Log.w("PreferansLab","Preference rollback failed",failure);
        }
        return false;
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
