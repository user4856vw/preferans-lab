package org.preferanslab;

import org.json.*;
import java.util.*;

/** Versioned, seat-explicit terminal fixture. Never invoked on a live or
 * non-revealable deal. No actual deal RNG seed or private session dump.
 */
final class DealExport {
    static final String SCHEMA="preferans-lab.deal.v1";
    static int owner(JSONArray hands,int card)throws JSONException{
        int seat=-1;
        for(int p=0;p<3;p++)if((hands.getLong(p)&(1L<<card))!=0){
            if(seat>=0)throw new JSONException("duplicate card");seat=p;
        }
        if(seat<0)throw new JSONException("card outside playing hands");
        return seat;
    }
    static JSONArray array(int[] values)throws JSONException{return new JSONArray(values);}
    static JSONArray ledger(TableActivity t,boolean before)throws JSONException{
        JSONObject delta=t.model.optJSONObject("settlement");
        if(t.finishedRecorded&&t.rounds.length()>0)delta=PoolRecord.effective(t.rounds.getJSONObject(t.rounds.length()-1));
        JSONArray rows=new JSONArray();
        for(int i=0;i<3;i++){
            int pool=t.pool[i],mountain=t.mountain[i];JSONArray w=new JSONArray();
            if(before){pool-=delta.getJSONArray("pool").getInt(i);mountain-=delta.getJSONArray("mountain").getInt(i);}
            for(int j=0;j<3;j++)w.put(t.whists[i][j]-(before?delta.getJSONArray("whists").getJSONArray(i).getInt(j):0));
            rows.put(new JSONObject().put("seat",i).put("pool",pool).put("mountain",mountain).put("whists",w));
        }
        return rows;
    }
    static JSONObject fixture(TableActivity t)throws JSONException{
        if(!t.done()||t.review.distribution==null||
                (t.competitive&&t.model.optBoolean("unplayed")&&!t.revealUnplayed))
            throw new JSONException("complete export requires permitted terminal review");
        JSONObject d=t.review.distribution;
        JSONArray original=d.getJSONArray("original"),after=d.getJSONArray("after");
        JSONObject f=new JSONObject().put("schema",SCHEMA)
            .put("appVersion","0.4.2").put("sourceRevision",BuildConfig.SOURCE_REVISION)
            .put("cardEncoding","0..31; suits S,H,D,C; ranks A,K,Q,J,10,9,8,7; masks unsigned 32-bit")
            .put("bidEncoding","-1 pass; 0..14 six to eight S,C,D,H,NT; 15 misere; 16..25 nine to ten S,C,D,H,NT")
            .put("seatEncoding","0 human,1 opponent 1,2 opponent 2; clockwise increasing")
            .put("profileId",t.profile).put("profile",t.profileName()).put("competitive",t.competitive)
            .put("auctionMode",t.auctionMode()).put("dealNumber",t.dealNumber)
            .put("firstHand",t.leader).put("secondHand",(t.leader+1)%3).put("thirdHand",(t.leader+2)%3).put("declarer",t.raspas()?-1:t.declarer())
            .put("finalBid",t.raspas()?-1:t.auctionMode()?t.model.optInt("bid",-1):t.bidRank(t.level,t.mode))
            .put("contract",t.contract()).put("trumpMode",t.mode).put("level",t.level)
            .put("raspas",t.raspas()).put("unplayed",t.model.optBoolean("unplayed"))
            .put("originalHands",original).put("talon",d.getLong("talon")).put("talonOrder",d.getJSONArray("talonOrder"))
            .put("discard",d.getLong("discard")).put("playingHands",after)
            .put("raspasStreak",t.streak).put("initialMountain",array(t.initialMountain))
            .put("openMisere",t.open).put("revealUnplayed",t.revealUnplayed)
            .put("samplesAtExport",t.samples).put("analysisSeedSigned64",Long.toString(t.analysis))
            .put("usedHint",t.usedHint).put("usedAuto",t.usedAuto).put("usedReplay",t.usedReplay);
        JSONArray bids=new JSONArray();int turn=t.leader,passed=0;
        for(int bid:t.auction){
            bids.put(new JSONObject().put("seat",turn).put("bid",bid).put("label",t.bidName(bid)));
            if(bid<0)passed|=1<<turn;
            if(passed!=7){do{turn=(turn+1)%3;}while((passed&(1<<turn))!=0);}
        }
        f.put("auction",bids);
        JSONArray defence=new JSONArray();
        for(int i=0;i<t.defence.size();i++)defence.put(new JSONObject().put("seat",(t.declarer()+1+i)%3).put("whist",t.defence.get(i)==1));
        f.put("defence",defence).put("whistMask",t.model.optInt("whistMask"));
        JSONArray play=new JSONArray();
        for(int i=0;i<t.path.size();i++){
            int card=t.path.get(i);
            play.put(new JSONObject().put("trick",i/3+1).put("position",i%3)
                .put("seat",owner(after,card)).put("card",card).put("label",t.cardName(card)));
        }
        f.put("play",play).put("tricks",t.model.getJSONArray("tricks"));
        JSONObject delta=t.model.optJSONObject("settlement");
        f.put("settlement",delta==null?JSONObject.NULL:delta);
        if(t.competitive&&t.finishedRecorded&&delta!=null){
            JSONObject round=t.rounds.getJSONObject(t.rounds.length()-1);
            f.put("ledgerBefore",ledger(t,true)).put("ledgerAfter",ledger(t,false))
                .put("poolRuleVersion",PoolLedger.VERSION).put("poolTarget",t.poolTarget).put("poolClosed",t.poolFinished())
                .put("appliedSettlement",PoolRecord.effective(round))
                .put("poolHelp",round.opt("poolHelp")==null?JSONObject.NULL:round.opt("poolHelp"))
                .put("surplusMountainCredit",round.opt("surplusMountainCredit")==null?JSONObject.NULL:round.opt("surplusMountainCredit"))
                .put("poolResult",PoolRecord.finalResult(t.profile,t.currentLedger()));
        }
        f.put("recommendations",t.adviceLog).put("recommendationsTruncated",t.adviceLogTruncated)
            .put("recommendationScope","Recorded accepted human hints only; empty/partial history is not proof of no advice. Bot actions recorded in auction/defence/play. No post-hoc recomputation.");
        return f;
    }
    static String text(TableActivity t)throws JSONException{
        JSONObject f=fixture(t);
        StringBuilder s=new StringBuilder("Preferans Lab · "+t.profileName()+" · "+t.contract()+" · Раздача "+t.dealNumber+"\n");
        s.append("Первая рука: ").append(t.player(t.leader)).append(" · Разыгрывающий: ").append(t.raspas()?"—":t.player(t.declarer())).append("\n");
        for(int p=0;p<3;p++)s.append(t.player(p)).append(" · ").append(t.handPositionLabel(p)).append('\n');
        for(String key:new String[]{"originalHands","playingHands"}){
            s.append(key.equals("originalHands")?"Исходный расклад:\n":"После сноса / при распасовке:\n");
            JSONArray hands=f.getJSONArray(key);
            for(int i=0;i<3;i++)s.append(t.player(i)).append(": ").append(t.names(hands.getLong(i))).append('\n');
        }
        JSONArray talon=f.getJSONArray("talonOrder");
        s.append("Прикуп (порядок): ").append(t.cardName(talon.getInt(0))).append(' ').append(t.cardName(talon.getInt(1))).append('\n');
        s.append("Снос: ").append(t.names(f.getLong("discard"))).append('\n');
        s.append("Торговля: ");
        for(int i=0;i<f.getJSONArray("auction").length();i++){
            JSONObject a=f.getJSONArray("auction").getJSONObject(i);
            s.append(t.player(a.getInt("seat"))).append(' ').append(a.getString("label")).append(" · ");
        }
        s.append("\nВистование: ");
        for(int i=0;i<f.getJSONArray("defence").length();i++){
            JSONObject a=f.getJSONArray("defence").getJSONObject(i);
            s.append(t.player(a.getInt("seat"))).append(a.getBoolean("whist")?" Вист":" Пас").append(" · ");
        }
        s.append('\n');
        JSONArray play=f.getJSONArray("play");
        for(int i=0;i<play.length();i++){
            JSONObject a=play.getJSONObject(i);
            if(i%3==0)s.append(i/3+1).append(". ");
            s.append('[').append(a.getInt("seat")).append("] ").append(a.getString("label")).append(' ');
            if(i%3==2)s.append('\n');
        }
        s.append("Взятки (0/1/2): ").append(f.getJSONArray("tricks")).append('\n');
        s.append("Запись: ").append(f.get("settlement")).append('\n');
        s.append("Зафиксированные подсказки: ").append(t.adviceLog.length()).append('\n');
        s.append("\n--- ").append(SCHEMA).append(" ---\n").append(f.toString());
        return s.toString();
    }
}
