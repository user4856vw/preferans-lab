package org.preferanslab;

import android.content.Context;
import android.content.Intent;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.security.SecureRandom;
import java.util.UUID;

/** Full pre-auction deal, stored only in the training namespace. */
final class TrainingAuction {
    static final String DRAFT = "auction-draft";
    private static final SecureRandom RANDOM = new SecureRandom();
    final long[] hands;
    final int[] talon;
    final int leader, profile, samples, viewer;
    final boolean open;
    final long analysis;
    final String id, publicSeed, title, sourceId, note;
    final JSONObject checkpoint;

    private TrainingAuction(String id, long[] hands, int[] talon, int leader, int profile, int samples, int viewer,
                            boolean open, long analysis, String publicSeed, JSONObject checkpoint,
                            String title, String sourceId, String note) {
        validateDeal(hands,talon);
        if(leader<0||leader>2||profile<0||profile>2||samples<1||samples>128||viewer<0||viewer>2||
                (!open&&!publicSeed.isEmpty()))throw new IllegalArgumentException("Invalid training auction");
        this.id=id;this.hands=hands.clone();this.talon=talon.clone();
        this.leader=leader;this.profile=profile;this.samples=samples;this.viewer=viewer;
        this.open=open;this.analysis=analysis;this.publicSeed=publicSeed;this.checkpoint=checkpoint;
        this.title=title;this.sourceId=sourceId;this.note=note;
    }

    static void validateDeal(long[] hands,int[] talon){
        if(hands.length!=3||talon.length!=2||talon[0]<0||talon[0]>31||talon[1]<0||talon[1]>31||talon[0]==talon[1])
            throw new IllegalArgumentException("Нужны три полные руки и две разные карты прикупа.");
        long seen=(1L<<talon[0])|(1L<<talon[1]);
        for(long hand:hands){
            if(hand<0||hand>TrainingScenario.DECK||Long.bitCount(hand)!=10||(seen&hand)!=0)
                throw new IllegalArgumentException("В каждой руке должно быть 10 карт без повторов и карт из прикупа.");
            seen|=hand;
        }
    }

    static TrainingAuction create(boolean open,int viewer,int profile,int first,int samples,String seed,long[] deal,int[] talon)
            throws JSONException {
        if(!open&&!seed.isEmpty())throw new IllegalArgumentException("Blind training uses a private random draw");
        boolean randomized=deal==null;
        long drawn=seed.isEmpty()?RANDOM.nextLong():Long.parseLong(seed);
        String visible=open&&deal==null?Long.toString(drawn):"";
        if(deal==null){
            JSONObject random=new JSONObject(TrainingScenario.randomHands(drawn,10,-1,first,0,profile,6));
            JSONArray cards=random.getJSONArray("hands"), ordered=random.getJSONArray("talon");
            deal=new long[]{cards.getLong(0),cards.getLong(1),cards.getLong(2)};
            talon=new int[]{ordered.getInt(0),ordered.getInt(1)};
        }
        long[] rotated={deal[viewer],deal[(viewer+1)%3],deal[(viewer+2)%3]};
        return new TrainingAuction(UUID.randomUUID().toString(),rotated,talon,(first-viewer+3)%3,profile,samples,viewer,
            open,RANDOM.nextLong(),visible,null,randomized?"Случайная раздача":"Учебная торговля","","");
    }

    TrainingAuction sourced(String title,String sourceId,String note){
        return new TrainingAuction(id,hands,talon,leader,profile,samples,viewer,open,analysis,publicSeed,checkpoint,title,sourceId,note);
    }

    TrainingAuction withBudget(int budget){
        return new TrainingAuction(id,hands,talon,leader,profile,budget,viewer,open,analysis,publicSeed,checkpoint,title,sourceId,note);
    }

    static TrainingAuction cataloguePosition(JSONObject item, int viewer, int budget, boolean open) throws JSONException {
        JSONObject deal=item.getJSONObject("auction");
        JSONArray cards=deal.getJSONArray("hands");
        long[] hands={cards.getLong(0),cards.getLong(1),cards.getLong(2)};
        return create(open,viewer,item.optInt("profile"),deal.getInt("first"),budget,"",
            hands,DealArchive.integers(deal.getJSONArray("talon"),2))
            .sourced(item.getString("title"),item.getString("provenance"),item.getString("note"));
    }

    JSONObject document(JSONObject state) throws JSONException {
        return new JSONObject().put("schema","org.preferanslab.training-auction/1").put("id",id)
            .put("hands",new JSONArray(hands)).put("talon",new JSONArray(talon)).put("leader",leader).put("profile",profile)
            .put("samples",samples).put("viewer",viewer).put("open",open).put("analysis",analysis).put("publicSeed",publicSeed)
            .put("title",title).put("sourceId",sourceId).put("note",note)
            .put("checkpoint",state==null?JSONObject.NULL:state);
    }

    static TrainingAuction read(String raw) throws JSONException {
        JSONObject j=new JSONObject(raw);
        if(!"org.preferanslab.training-auction/1".equals(j.getString("schema")))throw new JSONException("Invalid auction schema");
        UUID.fromString(j.getString("id"));
        JSONArray hands=j.getJSONArray("hands");
        return new TrainingAuction(j.getString("id"),new long[]{hands.getLong(0),hands.getLong(1),hands.getLong(2)},
            DealArchive.integers(j.getJSONArray("talon"),2),j.getInt("leader"),j.getInt("profile"),j.getInt("samples"),j.getInt("viewer"),
            j.getBoolean("open"),j.getLong("analysis"),j.getString("publicSeed"),j.optJSONObject("checkpoint"),
            j.getString("title"),j.getString("sourceId"),j.getString("note"));
    }

    void open(Context context) throws JSONException {
        context.startActivity(new Intent(context,TableActivity.class).putExtra(TrainingScenario.AUCTION,document(checkpoint).toString()));
    }

    static native String state(long[] hands,int[] talon,long analysis,int leader,int[] bids,long discard,int declared,int[] defence,
                               int[] moves,int budget,boolean open,int action,int profile,boolean review);
}
