package org.preferanslab;

import android.content.Context;
import android.content.Intent;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.security.SecureRandom;
import java.util.Locale;
import java.util.UUID;

/** Full pre-auction deal, stored only in the training namespace. */
final class TrainingAuction {
    private static final String CURRENT_SCHEMA = "org.preferanslab.training-auction/2";
    private static final String EARLIER_SCHEMA = "org.preferanslab.training-auction/1";

    enum Source {
        RANDOM, EDITOR, ARCHIVE, CATALOGUE, LEGACY;
        String code(){return name().toLowerCase(Locale.ROOT);}
        static Source read(String value) throws JSONException {
            for(Source item:values())if(item.code().equals(value))return item;
            throw new JSONException("Invalid training auction source");
        }
    }

    static final String DRAFT = "auction-draft";
    private static final SecureRandom RANDOM = new SecureRandom();
    final long[] hands;
    final int[] talon;
    final int leader, profile, samples, viewer, opponentPolicy;
    final boolean open;
    final Source source;
    final long analysis;
    final String id, publicSeed, title, sourceId, note;
    final JSONObject checkpoint;

    private TrainingAuction(String id, long[] hands, int[] talon, int leader, int profile, int samples, int viewer,
                            boolean open, long analysis, String publicSeed, JSONObject checkpoint,
                            String title, String sourceId, String note, Source source,int opponentPolicy) {
        validateDeal(hands,talon);
        if(leader<0||leader>2||profile<0||profile>2||samples<1||samples>128||viewer<0||viewer>2||opponentPolicy<1||opponentPolicy>2||
                (!open&&!publicSeed.isEmpty()))throw new IllegalArgumentException("Invalid training auction");
        this.id=id;this.hands=hands.clone();this.talon=talon.clone();
        this.leader=leader;this.profile=profile;this.samples=samples;this.viewer=viewer;this.opponentPolicy=opponentPolicy;
        this.open=open;this.analysis=analysis;this.publicSeed=publicSeed;this.checkpoint=checkpoint;
        if(source==Source.RANDOM&&!sourceId.isEmpty()||!publicSeed.isEmpty()&&source!=Source.RANDOM&&source!=Source.LEGACY)
            throw new IllegalArgumentException("Invalid training auction provenance");
        this.title=title;this.sourceId=sourceId;this.note=note;this.source=source;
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
        if(!seed.isEmpty()&&(!open||deal!=null))
            throw new IllegalArgumentException("A seed is available only for a new open draw");
        if(viewer<0||viewer>2||first<0||first>2)throw new IllegalArgumentException("Invalid training seat");
        boolean randomized=deal==null;
        long drawn=randomized?(seed.isEmpty()?RANDOM.nextLong():Long.parseLong(seed)):0;
        String visible=open&&deal==null?Long.toString(drawn):"";
        if(deal==null){
            JSONObject random=new JSONObject(TrainingScenario.randomHands(drawn,10,-1,first,0,profile,6));
            JSONArray cards=random.getJSONArray("hands"), ordered=random.getJSONArray("talon");
            deal=new long[]{cards.getLong(0),cards.getLong(1),cards.getLong(2)};
            talon=new int[]{ordered.getInt(0),ordered.getInt(1)};
        }
        long[] rotated={deal[viewer],deal[(viewer+1)%3],deal[(viewer+2)%3]};
        return new TrainingAuction(UUID.randomUUID().toString(),rotated,talon,(first-viewer+3)%3,profile,samples,viewer,
            open,RANDOM.nextLong(),visible,null,randomized?"Случайная раздача":"Редактор расклада",
            randomized?"":"editor", "",randomized?Source.RANDOM:Source.EDITOR,2);
    }

    TrainingAuction sourced(Source source,String title,String sourceId,String note){
        return new TrainingAuction(id,hands,talon,leader,profile,samples,viewer,open,analysis,publicSeed,checkpoint,title,sourceId,note,source,opponentPolicy);
    }

    TrainingAuction withBudget(int budget){
        return new TrainingAuction(id,hands,talon,leader,profile,budget,viewer,open,analysis,publicSeed,checkpoint,title,sourceId,note,source,opponentPolicy);
    }

    static TrainingAuction cataloguePosition(JSONObject item, int viewer, int budget, boolean open) throws JSONException {
        JSONObject deal=item.getJSONObject("auction");
        JSONArray cards=deal.getJSONArray("hands");
        long[] hands={cards.getLong(0),cards.getLong(1),cards.getLong(2)};
        return create(open,viewer,item.optInt("profile"),deal.getInt("first"),budget,"",
            hands,DealArchive.integers(deal.getJSONArray("talon"),2))
            .sourced(Source.CATALOGUE,item.getString("title"),item.getString("provenance"),item.getString("note"));
    }

    JSONObject document(JSONObject state) throws JSONException {
        return new JSONObject().put("schema",CURRENT_SCHEMA).put("id",id)
            .put("hands",new JSONArray(hands)).put("talon",new JSONArray(talon)).put("leader",leader).put("profile",profile)
            .put("samples",samples).put("viewer",viewer).put("open",open).put("analysis",analysis).put("publicSeed",publicSeed)
            .put("title",title).put("sourceId",sourceId).put("note",note)
            .put("source",source.code()).put("previouslyExposed",previouslyExposed()).put("opponentPolicyVersion",opponentPolicy)
            .put("checkpoint",state==null?JSONObject.NULL:state);
    }

    static TrainingAuction read(String raw) throws JSONException {
        JSONObject j=new JSONObject(raw);
        String schema=j.getString("schema");
        // Version 1 recorded cards and visibility without identifying their source.
        // Retain the draft and classify that unknown provenance conservatively.
        Source origin;
        if(EARLIER_SCHEMA.equals(schema))origin=Source.LEGACY;
        else if(CURRENT_SCHEMA.equals(schema)){
            origin=Source.read(j.getString("source"));
            if(DealArchive.flag(j,"previouslyExposed")!=(origin!=Source.RANDOM))
                throw new JSONException("Invalid prior exposure");
        }else throw new JSONException("Invalid auction schema");
        String id=j.getString("id");
        if(!UUID.fromString(id).toString().equals(id))throw new JSONException("Invalid training identity");
        JSONArray cards=j.getJSONArray("hands");
        if(cards.length()!=3)throw new JSONException("Invalid training hands");
        long[] hands=new long[3];
        for(int i=0;i<3;i++)hands[i]=DealArchive.mask(cards.get(i));
        return new TrainingAuction(id,hands,DealArchive.integers(j.getJSONArray("talon"),2),DealArchive.integer(j,"leader"),
            DealArchive.integer(j,"profile"),DealArchive.integer(j,"samples"),DealArchive.integer(j,"viewer"),
            DealArchive.flag(j,"open"),DealArchive.integral(j.get("analysis")),j.getString("publicSeed"),j.optJSONObject("checkpoint"),
            j.getString("title"),j.getString("sourceId"),j.getString("note"),origin,
            j.has("opponentPolicyVersion")?DealArchive.integer(j,"opponentPolicyVersion"):1);
    }

    boolean previouslyExposed(){return source!=Source.RANDOM;}

    JSONObject archivedOrigin(boolean hindsight) throws JSONException {
        return new JSONObject().put("version",1).put("studyId",id).put("source",source.code())
            .put("sourceId",sourceId).put("title",title).put("note",note).put("viewer",viewer)
            .put("previouslyExposed",previouslyExposed()).put("hindsight",hindsight||previouslyExposed());
    }

    void open(Context context) throws JSONException {
        context.startActivity(new Intent(context,TableActivity.class).putExtra(TrainingScenario.AUCTION,document(checkpoint).toString()));
    }

    static native String statePolicy(long[] hands,int[] talon,long analysis,int leader,int[] bids,long discard,int declared,int[] defence,
                               int[] moves,int budget,boolean open,int action,int profile,boolean review,int policy);
    static native String state(long[] hands,int[] talon,long analysis,int leader,int[] bids,long discard,int declared,int[] defence,
                               int[] moves,int budget,boolean open,int action,int profile,boolean review);
}
