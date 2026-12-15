package org.preferanslab;

import android.content.Context;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

/** Read-only, versioned projection of the three authorities for statistics. */
final class StatisticsSnapshot {
    static final String SCHEMA = "org.preferanslab.statistics/1";
    private static final String[] COMPETITIVE = {"manual","assisted","auto","unknown"};

    static JSONObject read(Context context) throws JSONException, java.io.IOException {
        Map<String,?> indexedRows;
        List<Map<String,?>> sessions=new ArrayList<>(3);
        synchronized(LabStats.class) {
            indexedRows=context.getSharedPreferences(LabStats.ROUNDS,0).getAll();
            for(int profile=0;profile<3;profile++)sessions.add(CompetitiveSessionStore.snapshot(context,profile));
        }
        Map<String,Round> rounds = new TreeMap<>();
        int unreadIndex = 0, unreadLedgers = 0, unidentified = 0, conflicts = 0, unreadRetirements = 0;
        long retired = 0;
        for (Map.Entry<String,?> entry : indexedRows.entrySet()) {
            try {
                if (!(entry.getValue() instanceof String)) throw new JSONException("round index value");
                Round round = new Round(new JSONObject((String)entry.getValue()));
                if (!round.key.equals(entry.getKey())) throw new JSONException("round index key");
                rounds.put(round.key,round);
            } catch (JSONException invalid) {
                unreadIndex++;
            }
        }
        for (int profile=0;profile<3;profile++) {
            Map<String,?> session=sessions.get(profile);
            for(Map.Entry<String,?> entry:session.entrySet()) {
                if(!entry.getKey().startsWith(CompetitiveSessionStore.RETIRED_PREFIX))continue;
                try {
                    retired+=CompetitiveSessionStore.retiredCount(profile,entry.getKey(),entry.getValue());
                } catch(Exception invalid) {
                    unreadRetirements++;
                }
            }
            try {
                String saved=CompetitiveSessionStore.rawState(session);
                CompetitiveSessionStore.validateLifecycle(session,saved);
                if(saved==null)continue;
                JSONArray ledger=SessionSnapshot.read(saved,profile).getJSONArray("rounds");
                for(int index=0;index<ledger.length();index++) {
                    JSONObject row=ledger.getJSONObject(index);
                    if(!row.has("id")) { unidentified++; continue; }
                    Round canonical = new Round(row);
                    Round former = rounds.put(canonical.key,canonical);
                    if (former!=null && !former.sameFacts(canonical)) conflicts++;
                }
            } catch (Exception invalid) {
                unreadLedgers++;
            }
        }
        JSONArray competitive = new JSONArray();
        for(int profile=0;profile<3;profile++) for(String category:COMPETITIVE) {
            Totals totals=new Totals();
            for(Round round:rounds.values()) if(round.profile==profile&&category.equals(round.category)) totals.add(round);
            if(totals.settled>0) competitive.put(totals.document(profile,category));
        }

        Map<String,?> counters=context.getSharedPreferences(LabStats.TRAINING,0).getAll();
        JSONArray training=new JSONArray(), legacyResearch=new JSONArray();
        for(Map.Entry<String,?> item:new TreeMap<>(counters).entrySet()) {
            if(!(item.getValue() instanceof Long)||((Long)item.getValue())<0)continue;
            String[] key=item.getKey().split("/");
            if(key.length<2)continue;
            JSONObject metric=metric(key,(Long)item.getValue());
            if(metric==null)continue; // Internal completion identities are deliberately excluded.
            String measure=metric.getString("metric");
            if(key.length==4&&oneOf(measure,"tricks","success","zero")) {
                String prefix=item.getKey().substring(0,item.getKey().lastIndexOf('/')+1);
                Object games=counters.get(prefix+"games");
                boolean available=games instanceof Long&&(Long)games>0;
                metric.put("denominator",available?games:JSONObject.NULL)
                    .put("perDeal",available?(Long)item.getValue()/(double)(Long)games:JSONObject.NULL);
            }
            if(key[0].equals("auto"))legacyResearch.put(metric);
            else training.put(metric);
        }
        Object automaticRuns;
        try {automaticRuns=new AutomaticExperimentArchive(context).runs().size();}
        catch(java.io.IOException unavailable) {automaticRuns=JSONObject.NULL;}
        return new JSONObject().put("schema",SCHEMA).put("competitive",competitive)
                .put("unidentifiedCurrentLedgerRows",unidentified).put("unidentifiedRetiredLedgerRows",retired)
                .put("unreadableRetiredLedgers",unreadRetirements).put("unreadableIndexRows",unreadIndex)
                .put("unreadableLedgers",unreadLedgers).put("indexConflicts",conflicts)
                .put("training",training).put("research",new JSONObject()
                    .put("pairedRuns",new PairedExperimentArchive(context).runs().size())
                    .put("automaticRuns",automaticRuns)
                    .put("importedPairedCapsules",new PairedExperimentArchive(context).imported().size())
                    .put("legacyCounters",legacyResearch));
    }

    private static JSONObject metric(String[] key,long count) throws JSONException {
        String group=key[0], metric=key[key.length-1], visibility="unknown", method="unknown", contract="";
        switch(group) {
        case "training":
            if(key.length!=3 || !oneOf(key[1],"closed","open","pickup") ||
                    !oneOf(metric,"sessions","moves","rewinds","analyses","completed variations")) return null;
            if(!key[1].equals("pickup")) visibility=key[1];
            else group="pickup";
            break;
        case "table":
        case "practice_auction":
            if(key.length==3 && group.equals("practice_auction") && metric.equals("analyses") &&
                    oneOf(key[1],"open","hindsight")) {
                visibility=key[1].equals("open")?"open":"replay";
                break;
            }
            if(key.length!=4 || !oneOf(metric,"games","tricks","success"))return null;
            method=key[1].startsWith("open_")?key[1].substring(5):key[1];
            if(!oneOf(method,"manual","assisted","auto","replay","hindsight"))return null;
            if(oneOf(method,"replay","hindsight")) visibility="replay";
            else if(key[1].startsWith("open_")) visibility="open";
            else if(group.equals("table")) visibility="closed";
            contract=key[2];
            if(group.equals("table")?!contract.matches("[0-5]"):!oneOf(contract,"raspas","contract"))return null;
            break;
        case "auto":
            if(key.length==4 && key[1].equals("results") && key[2].matches("[0-5]") &&
                    oneOf(metric,"games","tricks","zero")) contract=key[2];
            else if(key.length!=2||!oneOf(metric,"sessions","moves","rewinds","analyses","completed variations")) return null;
            break;
        default: return null;
        }
        return new JSONObject().put("source",group).put("visibility",visibility).put("method",method)
            .put("contract",contract.isEmpty()?JSONObject.NULL:contract).put("metric",metric).put("count",count);
    }

    static String roundKey(JSONObject row) throws JSONException {
        String id=PairedExperimentArchive.string(row,"id");
        int profile=number(row,"profile",0,2);
        if(!id.matches("[0-9a-f]{1,16}:[0-9a-f]{1,16}"))throw new JSONException("invalid settlement identity");
        return profile+":"+id;
    }

    private static boolean oneOf(String value,String... options) {
        for(String candidate:options) if(candidate.equals(value)) return true;
        return false;
    }

    private static int number(JSONObject data,String key,int from,int to) throws JSONException {
        long value=DealArchive.integral(data.get(key));
        if(value<from||value>to)throw new JSONException("invalid "+key);
        return (int)value;
    }

    private static int[] totals(JSONArray values,int limit) throws JSONException {
        if(values.length()!=3)throw new JSONException("invalid vector");
        int[] result=new int[3];
        for(int i=0;i<result.length;i++) {
            long count=DealArchive.integral(values.get(i));
            if(count<0||count>limit)throw new JSONException("invalid vector value");
            result[i]=(int)count;
        }
        return result;
    }

    private static final class Round {
        final String key,category;
        final int profile,declarer,bid,own,whistMask,pool,heap;
        final long net;
        final boolean unplayed;

        Round(JSONObject row) throws JSONException {
            key=roundKey(row);
            profile=number(row,"profile",0,2);
            String type=row.optString("category","");
            category=oneOf(type,"manual","assisted","auto")?type:"unknown";
            declarer=number(row,"declarer",-1,2);
            bid=number(row,"bid",-1,25);
            unplayed=DealArchive.flag(row,"unplayed");
            whistMask=number(row,"whistMask",0,7);
            int[] tricks=totals(row.getJSONArray("tricks"),10);
            if(tricks[0]+tricks[1]+tricks[2]!=(unplayed?0:10))throw new JSONException("invalid trick total");
            own=tricks[0];
            JSONObject settlement=row.getJSONObject("settlement");
            pool=totals(settlement.getJSONArray("pool"),Integer.MAX_VALUE)[0];
            heap=totals(settlement.getJSONArray("mountain"),Integer.MAX_VALUE)[0];
            JSONArray whists=settlement.getJSONArray("whists");
            if(whists.length()!=3)throw new JSONException("invalid whists");
            int[] outgoing=totals(whists.getJSONArray(0),Integer.MAX_VALUE);
            net=(long)outgoing[1]+outgoing[2]-totals(whists.getJSONArray(1),Integer.MAX_VALUE)[0]
                    -totals(whists.getJSONArray(2),Integer.MAX_VALUE)[0];
        }

        boolean sameFacts(Round other) {
            return category.equals(other.category)&&declarer==other.declarer&&bid==other.bid&&own==other.own&&
                unplayed==other.unplayed&&whistMask==other.whistMask&&pool==other.pool&&heap==other.heap&&net==other.net;
        }
    }

    private static final class Totals {
        long settled,unplayed,declared,won,misere,clean,defended,whisted,raspas,own,played,pool,mountain,whists;
        void add(Round r) {
            settled++;
            if(r.unplayed)unplayed++;
            else {played++;own+=r.own;}
            if(r.declarer<0)raspas++;
            else if(r.declarer==0) {
                declared++;
                if(r.bid==15) {misere++;if(r.own==0)clean++;}
                int level=6+(r.bid-(r.bid>15?1:0))/5;
                if(r.unplayed||(r.bid==15?r.own==0:r.own>=level))won++;
            } else {
                defended++;
                if((r.whistMask&1)!=0)whisted++;
            }
            pool+=r.pool;mountain+=r.heap;whists+=r.net;
        }

        JSONObject document(int profile,String category) throws JSONException {
            return new JSONObject().put("profile",profile).put("category",category).put("settled",settled)
                .put("unplayed",unplayed).put("declared",declared).put("won",won).put("misere",misere).put("clean",clean)
                .put("defended",defended).put("whisted",whisted).put("raspas",raspas).put("played",played)
                .put("ownTricks",own).put("meanTricks",played==0?JSONObject.NULL:own/(double)played)
                .put("pool",pool).put("mountain",mountain).put("netWhists",whists);
        }
    }
}
