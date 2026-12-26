package org.preferanslab;

import android.content.Context;
import android.content.SharedPreferences;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.IOException;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Objects;
import java.util.UUID;

/** The active snapshot and retired unclassified rows share one convention's commit. */
final class CompetitiveSessionStore {
    static final String STATE="state";
    static final String LIFECYCLE="session-lifecycle.v1";
    static final String RETIRED_PREFIX="retired-ledger/";
    private static final String RETIRED_SCHEMA="org.preferanslab.retired-legacy-ledger/1";
    private static final String ACTIVE="active", CLOSED="closed";

    private CompetitiveSessionStore() {}

    static String name(int profile) {
        return profile==0?TableActivity.SESSION:TableActivity.SESSION+"_"+profile;
    }

    private static SharedPreferences preferences(Context c,int profile) {
        return c.getSharedPreferences(name(profile),Context.MODE_PRIVATE);
    }

    static Map<String,?> snapshot(Context c,int profile) {
        synchronized(LabStats.class) {return preferences(c,profile).getAll();}
    }

    static String rawState(Map<String,?> values) throws JSONException {
        Object raw=values.get(STATE);
        if(raw!=null&&!(raw instanceof String))throw new JSONException("Invalid active session value");
        return (String)raw;
    }

    static void validateLifecycle(Map<String,?> values,String raw) throws JSONException {
        Object mode=values.get(LIFECYCLE);
        if((ACTIVE.equals(mode)&&raw!=null)||(CLOSED.equals(mode)&&raw==null))return;
        if(mode==null&&values.keySet().stream().noneMatch(key->key.startsWith(RETIRED_PREFIX)))return;
        throw new JSONException("Competitive session lifecycle and active snapshot disagree");
    }

    static void validateRestoration(Context c,int profile,Map<String,?> values,String raw) throws Exception {
        validateLifecycle(values,raw);
        if(raw!=null||CLOSED.equals(values.get(LIFECYCLE)))return;
        File file=new File(c.getApplicationInfo().dataDir,"shared_prefs/"+name(profile)+".xml");
        if(!values.isEmpty()||new File(file.getPath()+".bak").exists()||
                file.exists()&&!SessionSnapshot.emptyPreferences(file))
            throw new JSONException("Missing competitive session record");
    }

    static boolean save(Context c,int profile,String raw) {
        synchronized(LabStats.class) {
            SharedPreferences store=preferences(c,profile);
            String old=store.getString(STATE,null),mode=store.getString(LIFECYCLE,null);
            Map<String,String> before=new LinkedHashMap<>(), change=new LinkedHashMap<>();
            if(!raw.equals(old)) {before.put(STATE,old);change.put(STATE,raw);}
            if(mode!=null&&!ACTIVE.equals(mode)) {before.put(LIFECYCLE,mode);change.put(LIFECYCLE,ACTIVE);}
            return LabStats.publishStrings(store,before,change);
        }
    }

    /**
     * The index is derived and can safely commit first. A failed session edit
     * leaves the same identified rows in both sources, joined by stable ID.
     */
    static boolean retire(Context c,int profile,String expected,JSONArray liveRows,String replacement)
            throws IOException,JSONException {
        synchronized(LabStats.class) {
            SharedPreferences store=preferences(c,profile);
            Map<String,?> before=store.getAll();
            String raw=rawState(before);
            if(!Objects.equals(expected,raw))throw new IOException("The saved competitive session changed");
            if(replacement!=null)SessionSnapshot.read(replacement,profile);

            JSONObject snapshot=null;
            int sourceVersion=0;
            if(raw!=null) {
                try {
                    JSONObject original=SessionSnapshot.readObject(raw);
                    long version=DealArchive.integral(original.get("version"));
                    snapshot=SessionSnapshot.normalize(original,profile);
                    sourceVersion=(int)version;
                } catch(IOException|JSONException invalid) {
                    // A separately confirmed new pool after rejected restoration
                    // keeps existing retirement records and uses the recovery route.
                    if(liveRows!=null||replacement==null)throw invalid;
                }
            }
            if(liveRows!=null) {
                validateLifecycle(before,raw);
                if(snapshot==null||!liveRows.toString().equals(snapshot.getJSONArray("rounds").toString()))
                    throw new IOException("The active ledger has uncommitted changes");
            }
            Map<String,String> change=new LinkedHashMap<>();
            change.put(STATE,replacement);
            change.put(LIFECYCLE,replacement==null?CLOSED:ACTIVE);
            if(snapshot!=null) {
                JSONArray rows=snapshot.getJSONArray("rounds");
                JSONArray unclassified=new JSONArray();
                for(int i=0;i<rows.length();i++) {
                    JSONObject row=rows.getJSONObject(i);
                    if(!row.has("id"))unclassified.put(row);
                }
                if(unclassified.length()>0) {
                    String id=UUID.randomUUID().toString();
                    String key=RETIRED_PREFIX+id;
                    if(before.containsKey(key))throw new IOException("Retirement identity already exists");
                    JSONObject record=new JSONObject().put("schema",RETIRED_SCHEMA).put("profile",profile).put("id",id)
                        .put("operation",replacement==null?"close":"reset").put("sourceSnapshotVersion",sourceVersion)
                        .put("sourceSnapshotSha256",PairedExperimentArchive.hash(raw)).put("rows",unclassified);
                    record.put("sha256",PairedExperimentArchive.hash(record.toString()));
                    change.put(key,record.toString());
                }
                if(!LabStats.recordRounds(c,rows))return false;
            }
            return LabStats.publishStrings(store,before,change);
        }
    }

    static int retiredCount(int profile,String key,Object value) throws IOException,JSONException {
        if(!(value instanceof String))throw new JSONException("Invalid retirement record value");
        JSONObject record=SessionSnapshot.readObject((String)value);
        String digest=PairedExperimentArchive.string(record,"sha256");
        record.remove("sha256");
        if(record.length()!=7||!RETIRED_SCHEMA.equals(record.opt("schema"))||
                !digest.equals(PairedExperimentArchive.hash(record.toString()))||
                DealArchive.integer(record,"profile")!=profile)
            throw new JSONException("Invalid retirement schema, convention or digest");
        String id=PairedExperimentArchive.string(record,"id");
        String operation=PairedExperimentArchive.string(record,"operation");
        int version=DealArchive.integer(record,"sourceSnapshotVersion");
        if(!id.matches("[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}")||!key.equals(RETIRED_PREFIX+id)||
                !(operation.equals("close")||operation.equals("reset"))||
                version<1||version>SessionSnapshot.VERSION||
                !PairedExperimentArchive.string(record,"sourceSnapshotSha256").matches("[0-9a-f]{64}"))
            throw new JSONException("Invalid retirement provenance");
        JSONArray rows=record.getJSONArray("rows");
        if(rows.length()==0)throw new JSONException("Empty legacy retirement");
        int previous=0;
        for(int i=0;i<rows.length();i++) {
            int ordinal=SessionSnapshot.unclassifiedOrdinal(rows.getJSONObject(i),profile);
            if(ordinal<=previous)throw new JSONException("Legacy ledger ordinals are out of order or duplicated");
            previous=ordinal;
        }
        return rows.length();
    }
}
