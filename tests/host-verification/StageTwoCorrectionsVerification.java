package org.preferanslab;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.os.Looper;
import android.text.TextUtils;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.Spinner;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.shadows.ShadowActivity;

import java.io.ByteArrayInputStream;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.TimeUnit;
import java.util.function.Predicate;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class StageTwoCorrectionsVerification {
    private static Context context(){return RuntimeEnvironment.getApplication();}
    private static SharedPreferences prefs(String name){return context().getSharedPreferences(name,0);}
    private static void idle(){Shadows.shadowOf(Looper.getMainLooper()).idle();}

    @Before public void initialize(){
        LabApplication.resources=new DeviceResources(context());
        for(String store:new String[]{TrainingScenario.STORE,DealArchive.STORE,TableActivity.SESSION,
                TableActivity.SESSION+"_1",TableActivity.SESSION+"_2","competitive_rounds_v1","cardplay_stats_v1","table"})
            assertTrue(prefs(store).edit().clear().commit());
        assertTrue(prefs("table").edit().putBoolean("pin_analysis",false).putBoolean("auto_forced",false).commit());
        assertTrue(prefs(TableActivity.SESSION).edit().putString("state","competition stays private").commit());
        assertTrue(prefs("competitive_rounds_v1").edit().putString("preceding","preceding settlement").commit());
    }

    private static TrainingAuction explicit(long seed,int convention,int first,int viewer,boolean open) throws JSONException {
        JSONObject deal=new JSONObject(TrainingScenario.randomHands(seed,10,-1,first,0,convention,6));
        JSONArray hands=deal.getJSONArray("hands");
        return TrainingAuction.create(open,viewer,convention,first,8,"",
            new long[]{hands.getLong(0),hands.getLong(1),hands.getLong(2)},DealArchive.integers(deal.getJSONArray("talon"),2));
    }

    private static Intent study(TrainingAuction draw,int mode,boolean unplayed) throws JSONException {
        int[] bids={-1,-1,-1};
        int declared=-1;
        long dead=0;
        int[] defence={};
        if(mode>=0){
            int myTurn=(3-draw.leader)%3;
            declared=mode==5?15:0;
            bids[myTurn]=declared;
            long twelve=draw.hands[0]|(1L<<draw.talon[0])|(1L<<draw.talon[1]);
            dead=Long.lowestOneBit(twelve);
            dead|=Long.lowestOneBit(twelve^dead);
            if(mode!=5)defence=unplayed?new int[]{0,0}:new int[]{1,1};
        }
        JSONObject cursor=new JSONObject().put("bids",new JSONArray(bids)).put("defence",new JSONArray(defence))
            .put("path",new JSONArray()).put("variants",new JSONArray()).put("discard",dead).put("declared",declared)
            .put("selected",0).put("counted",false).put("replayed",false).put("autoUsed",false).put("hintUsed",false);
        return new Intent(context(),TableActivity.class).putExtra(TrainingScenario.AUCTION,draw.document(cursor).toString());
    }

    private static void playToTerminal(TableActivity table) throws JSONException {
        assertTrue(table.paused);
        while(!table.done()){
            assertTrue(table.path.size()<30);
            JSONObject view=table.model;
            long hand=view.getJSONArray("hands").getLong(table.next());
            JSONArray cards=view.getJSONArray("table");
            int talon=view.optInt("talonCard",-1);
            int suit=talon>=0?talon/8:cards.length()==0?-1:cards.getInt(0)/8;
            long follow=suit<0?0:hand&(255L<<(8*suit));
            long trump=suit<0||table.mode<0||table.mode>=4?0:hand&(255L<<(8*table.mode));
            table.append(Long.numberOfTrailingZeros(follow!=0?follow:trump!=0?trump:hand));
        }
    }

    private static void assertCompetitionPreserved(){
        assertEquals("competition stays private",prefs(TableActivity.SESSION).getString("state",null));
        assertEquals("preceding settlement",prefs("competitive_rounds_v1").getString("preceding",null));
        assertEquals(1,prefs("competitive_rounds_v1").getAll().size());
        assertTrue(prefs(TableActivity.SESSION+"_1").getAll().isEmpty());
        assertTrue(prefs(TableActivity.SESSION+"_2").getAll().isEmpty());
    }

    @Test public void actualArchiveActivitiesRoundTripDistinctExplicitDealsAndAllContracts() throws Exception {
        DealArchive archive=new DealArchive(context());
        Set<String> seen=new HashSet<>();
        long[] seeds={24,91,432,613};
        int[] modes={0,0,5,-1};
        int[] viewers={1,0,2,1};
        for(int i=0;i<seeds.length;++i){
            TrainingAuction draw=explicit(seeds[i],i<2?0:i%3,(i+2)%3,viewers[i],true);
            JSONObject fixture;
            String id;
            try(ActivityController<TableActivity> source=Robolectric.buildActivity(TableActivity.class,study(draw,modes[i],false)).setup()){
                TableActivity table=source.get();
                assertFalse(table.competitive);
                playToTerminal(table);
                assertEquals(30,table.moves().length);
                fixture=DealExport.fixture(table);
                assertTrue(table.actionCache.get("save_completed").performClick());
                assertTrue(table.actionCache.get("save_completed").performClick());
                assertEquals(i+1,archive.list().size());
                id=archive.list().stream().map(entry->entry.id).filter(value->!seen.contains(value)).findFirst().get();
                seen.add(id);
            }
            archive.rename(id,"Explicit study "+i);
            DealArchive.Entry saved=archive.read(id);
            DealArchive.Replay original=DealArchive.Replay.fromEntry(saved);
            assertArrayEquals(draw.hands,original.original);
            assertArrayEquals(draw.talon,original.talon);
            assertEquals(draw.leader,original.first);
            assertEquals(modes[i],original.mode);
            assertEquals(draw.profile,original.profile);
            assertEquals(fixture.toString(),DealArchive.portableFixture(saved).toString());

            try(ActivityController<DealArchiveActivity> browser=Robolectric.buildActivity(DealArchiveActivity.class).setup()){
                DealArchiveActivity activity=browser.get();
                press(activity,v->v.getText().toString().startsWith(saved.title));
                press(activity,v->"Тренировка по раздаче".contentEquals(v.getText()));
                Intent replay=Shadows.shadowOf(activity).getNextStartedActivity();
                assertEquals(id,replay.getStringExtra(TableActivity.ARCHIVE_ID));
                try(ActivityController<TableActivity> train=Robolectric.buildActivity(TableActivity.class,replay).setup()){
                    assertFalse(train.get().competitive);
                    assertEquals(original.at(new int[0]).getJSONArray("hands").toString(),
                        train.get().model.getJSONArray("hands").toString());
                    for(int card:original.recorded)train.get().replayCard(card);
                    assertTrue(train.get().done());
                    assertEquals(fixture.getJSONArray("tricks").toString(),train.get().model.getJSONArray("tricks").toString());
                }
            }
            byte[] data=PortableDeal.original(saved).encode();
            JSONObject imported=PortableDeal.decode(data).fixture;
            for(String field:new String[]{"originalHands","playingHands","talonOrder","discard","trainingSource",
                    "firstHand","declarer","auction","defence","play","tricks","settlement"})
                assertEquals(field,fixture.get(field).toString(),imported.get(field).toString());
            assertEquals(draw.viewer,imported.getJSONObject("trainingSource").getInt("viewer"));
            assertFalse(saved.data.has("snapshot"));
            assertEquals(id,archive.importPortable(PortableDeal.decode(data)));
            assertEquals(i+1,archive.list().size());
            if(i==0)importViaActivity(data,id);
        }
        assertCompetitionPreserved();
    }

    @Test public void legacySnapshotWithPortableRestoresActualCardsAndKeepsConcealedReceiptsPrivate() throws Exception {
        TrainingAuction draw=explicit(19,1,1,2,true);
        JSONObject fixture, snapshot;
        try(ActivityController<TableActivity> source=Robolectric.buildActivity(TableActivity.class,study(draw,0,true)).setup()){
            TableActivity table=source.get();
            assertTrue(table.done()&&table.model.getBoolean("unplayed"));
            fixture=DealExport.fixture(table);
            snapshot=table.snapshot();
        }
        fixture.remove("trainingSource");
        JSONObject old=new JSONObject().put("archiveVersion",1).put("completed",true).put("competitiveOrigin",false)
            .put("withAuction",true).put("fullOpen",true).put("mode",0).put("level",6)
            .put("snapshot",snapshot).put("portable",fixture);
        DealArchive archive=new DealArchive(context());
        String id=archive.save(old);
        assertArrayEquals(draw.hands,DealArchive.Replay.fromEntry(archive.read(id)).original);
        assertTrue(PortableDeal.original(archive.read(id)).fixture.getBoolean("unplayed"));

        String hidden=new java.util.UUID(0,9).toString();
        old.put("competitiveOrigin",true);
        snapshot.put("revealUnplayed",false);
        assertTrue(prefs(DealArchive.STORE).edit().putString(hidden,old.toString()).commit());
        DealArchive.Entry concealed=archive.read(hidden);
        assertNull(DealArchive.Replay.fromEntry(concealed));
        assertThrows(JSONException.class,()->PortableDeal.original(concealed));
        assertCompetitionPreserved();
    }

    @Test public void explicitUnplayedAndTamperedAuctionRecordsFollowDisclosureAndValidation() throws Exception {
        TrainingAuction draw=explicit(515,2,1,0,false);
        try(ActivityController<TableActivity> source=Robolectric.buildActivity(TableActivity.class,study(draw,0,true)).setup()){
            TableActivity t=source.get();
            assertTrue(t.done()&&t.model.getBoolean("unplayed"));
            assertTrue(t.completeShareAllowed());
            assertTrue(t.actionCache.get("save_completed").performClick());
            DealArchive.Entry entry=new DealArchive(context()).list().get(0);
            JSONObject clean=DealArchive.portableFixture(entry);
            assertTrue(DealArchive.Replay.fromEntry(entry).unplayed);
            assertFalse(clean.getBoolean("competitive"));
            JSONObject forged=new JSONObject(clean.toString()).put("competitive",true).put("revealUnplayed",false);
            assertThrows(JSONException.class,()->PortableDeal.completed(forged));
            JSONObject wrongBid=new JSONObject(clean.toString()).put("finalBid",1);
            assertThrows(IllegalArgumentException.class,()->PortableDeal.completed(wrongBid));
            JSONObject wrongDealer=new JSONObject(clean.toString());
            wrongDealer.getJSONArray("auction").getJSONObject(0).put("seat",(draw.leader+1)%3);
            assertThrows(JSONException.class,()->PortableDeal.completed(wrongDealer));
            JSONObject wrongAccounting=new JSONObject(clean.toString());
            wrongAccounting.getJSONObject("settlement").getJSONArray("pool").put(0,99);
            assertThrows(JSONException.class,()->PortableDeal.completed(wrongAccounting));
        }
        assertCompetitionPreserved();
    }

    @Test public void closedEditorArchiveAndCatalogueCarryHindsightThroughResumeAndReplay() throws Exception {
        // Use the real supplied archive route, including the setup controls.
        TrainingAuction draw=editViaSetup(explicit(937,0,0,0,false));
        String id=new DealArchive(context()).save(unplayedArchive(explicit(938,0,0,1,false)));
        Intent address=new Intent(context(),TrainingSetupActivity.class).putExtra(TrainingSetupActivity.ARCHIVE_ENTRY,id);
        TrainingAuction fromArchive;
        try(ActivityController<TrainingSetupActivity> activity=Robolectric.buildActivity(TrainingSetupActivity.class,address).setup()){
            TrainingSetupActivity setup=activity.get();
            View root=setup.getWindow().getDecorView();
            ((Spinner)find(root,Spinner.class,v->"Карты".contentEquals(v.getContentDescription()))).setSelection(0);
            ((Spinner)find(root,Spinner.class,v->"Начало".contentEquals(v.getContentDescription()))).setSelection(1);
            press(setup,v->"Открыть сохранённую позицию".contentEquals(v.getText()));
            Intent launched=Shadows.shadowOf(setup).getNextStartedActivity();
            fromArchive=TrainingAuction.read(launched.getStringExtra(TrainingScenario.AUCTION));
            assertEquals(TrainingAuction.Source.ARCHIVE,fromArchive.source);
            assertEquals(id,fromArchive.sourceId);
        }

        JSONArray cards=new JSONArray(Files.readString(Path.of("app/src/main/assets/training-library.json")));
        JSONObject catalogue=null;
        for(int i=0;i<cards.length();i++)if("AK-B-001".equals(cards.getJSONObject(i).getString("id")))catalogue=cards.getJSONObject(i);
        assertNotNull(catalogue);
        TrainingAuction literary=TrainingAuction.cataloguePosition(catalogue,2,8,false);
        assertEquals(TrainingAuction.Source.CATALOGUE,literary.source);
        assertEquals(catalogue.getString("provenance"),literary.sourceId);
        assertEquals(TrainingAuction.Source.EDITOR,draw.source);
        long old=prefs("cardplay_stats_v1").getLong("practice_auction/manual/contract/games",0);
        long reviewed=prefs("cardplay_stats_v1").getLong("practice_auction/hindsight/contract/games",0);
        for(TrainingAuction known:new TrainingAuction[]{fromArchive,literary,draw}){
            assertFalse(known.open);assertTrue(known.previouslyExposed());
            Intent intent=new Intent(context(),TableActivity.class).putExtra(TrainingScenario.AUCTION,known.document(null).toString());
            try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,intent).setup()){
                TableActivity table=activity.get();
                assertTrue(table.heading.getText().toString().contains("С учётом уже известных карт"));
                assertTrue(table.usedReplay);
                assertNull(table.model.optJSONArray("hands"));
                assertFalse(table.completeShareAllowed());
                assertFalse(table.shareText().contains("snapshot"));
                assertThrows(IllegalStateException.class,()->table.shareIntent(TableActivity.SHARE_JSON));
                TrainingAuction restored=TrainingAuction.read(TrainingScenario.storage(context()).getString(TrainingAuction.DRAFT,""));
                assertEquals(known.sourceId,restored.sourceId);
                assertTrue(restored.previouslyExposed());
                assertTrue(restored.checkpoint.getBoolean("replayed"));
            }
            try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,study(known,0,true)).setup()){
                assertTrue(activity.get().usedReplay);
                assertTrue(activity.get().heading.getText().toString().contains("С учётом уже известных карт"));
            }
        }
        assertEquals(old,prefs("cardplay_stats_v1").getLong("practice_auction/manual/contract/games",0));
        assertEquals(reviewed+3,prefs("cardplay_stats_v1").getLong("practice_auction/hindsight/contract/games",0));
        try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,study(draw,-1,false)).setup()){
            TableActivity table=activity.get();
            long legal=table.model.getLong("legal");
            assertNotEquals(0,legal);
            int card=Long.numberOfTrailingZeros(legal);
            table.append(card);
            table.rewind();
            assertArrayEquals(new int[0],table.moves());
            table.replayCard(card);
            assertArrayEquals(new int[]{card},table.moves());
            String saved=TrainingScenario.storage(context()).getString(TrainingAuction.DRAFT,"");
            Intent resume=new Intent(context(),TableActivity.class).putExtra(TrainingScenario.AUCTION,saved);
            try(ActivityController<TableActivity> continued=Robolectric.buildActivity(TableActivity.class,resume).setup()){
                assertArrayEquals(new int[]{card},continued.get().moves());
                assertTrue(continued.get().paused);
                assertTrue(continued.get().usedReplay);
                assertTrue(continued.get().heading.getText().toString().contains("С учётом уже известных карт"));
                assertTrue(continued.get().model.getJSONArray("hands").isNull(1));
                assertTrue(continued.get().model.getJSONArray("hands").isNull(2));
            }
        }
        assertCompetitionPreserved();
    }

    @Test public void blindCompletionIsCountedOnceAndOldDraftExposureStaysConservative() throws Exception {
        TrainingAuction blind=TrainingAuction.create(false,2,0,1,8,"",null,null);
        assertFalse(blind.previouslyExposed());
        Intent intent=study(blind,0,true);
        for(int i=0;i<2;++i){
            try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,intent).setup()){
                assertTrue(activity.get().done());
                assertFalse(activity.get().usedReplay);
                assertFalse(activity.get().heading.getText().toString().contains("С учётом уже известных карт"));
            }
        }
        JSONObject old=blind.document(null).put("schema","org.preferanslab.training-auction/1");
        old.remove("source");old.remove("previouslyExposed");
        TrainingAuction restored=TrainingAuction.read(old.toString());
        assertArrayEquals(blind.hands,restored.hands);
        assertEquals(TrainingAuction.Source.LEGACY,restored.source);
        assertTrue(restored.previouslyExposed());
        assertEquals(1,prefs("cardplay_stats_v1").getLong("practice_auction/manual/contract/games",0));
        assertEquals(0,prefs("cardplay_stats_v1").getLong("practice_auction/hindsight/contract/games",0));
        assertCompetitionPreserved();
    }

    @Test public void closedKnownDeckAdviceUsesOnlyActorInformation() throws Exception {
        TrainingAuction original=explicit(36,0,0,0,false);
        int mine=Long.numberOfTrailingZeros(original.hands[0]);
        int card1=Long.numberOfTrailingZeros(original.hands[1]);
        int card2=Long.numberOfTrailingZeros(original.hands[2]);
        long swap=(1L<<card1)|(1L<<card2);
        long[] alternate={original.hands[0],original.hands[1]^swap,original.hands[2]^swap};
        TrainingAuction.validateDeal(alternate,original.talon);
        assertNotEquals(original.hands[1],alternate[1]);
        int[] bids={0,-1,-1};
        long discard=(1L<<mine)|(1L<<original.talon[0]);
        int[] whists={1,1};
        JSONObject a=new JSONObject(TrainingAuction.state(original.hands,original.talon,7,0,bids,discard,0,whists,
            new int[0],8,false,1,0,false));
        JSONObject b=new JSONObject(TrainingAuction.state(alternate,original.talon,7,0,bids,discard,0,whists,
            new int[0],8,false,1,0,false));
        assertEquals(0,a.getInt("next"));
        assertNotEquals(0,a.getLong("legal"));
        assertTrue(a.getJSONArray("hands").isNull(1));
        assertTrue(a.getJSONArray("hands").isNull(2));
        assertEquals(8,a.getInt("analysisCount"));
        assertTrue(a.getJSONArray("analysis").length()>0);
        assertEquals(a.toString(),b.toString());
        JSONObject openA=new JSONObject(TrainingAuction.state(original.hands,original.talon,7,0,bids,discard,0,whists,
            new int[0],8,true,0,0,false));
        JSONObject openB=new JSONObject(TrainingAuction.state(alternate,original.talon,7,0,bids,discard,0,whists,
            new int[0],8,true,0,0,false));
        assertNotEquals(openA.getJSONArray("hands").toString(),openB.getJSONArray("hands").toString());
        assertCompetitionPreserved();
    }

    private static Map<String,JSONObject> catalogue() throws Exception {
        JSONArray rows=new JSONArray(Files.readString(Path.of("app/src/main/assets/training-library.json")));
        Map<String,JSONObject> indexed=new HashMap<>();
        for(int i=0;i<rows.length();++i){
            JSONObject row=rows.getJSONObject(i);
            assertNull(indexed.put(row.getString("id"),row));
        }
        return indexed;
    }

    @Test public void everyRecoveredCalculationIsReachableWithoutInventingUnknownCards() throws Exception {
        Map<String,JSONObject> cases=catalogue();
        assertEquals(9,cases.keySet().stream().filter(id->id.startsWith("AK-CALC-")).count());
        for(int i=1;i<=9;i++){
            String id="AK-CALC-00"+i;
            JSONObject item=cases.get(id);
            assertNotNull(id,item);
            assertTrue(item.getString("title").contains("Расчётливость"));
            assertTrue(item.getString("provenance").contains("599a33836c72089266d0e7e65b8b97dadc02d318c75dff7d16ef5b3361629312"));
            assertFalse(item.has("auction"));
            assertEquals(id,i==9,item.has("hands"));
            if(i<9)assertThrows(JSONException.class,()->TrainingScenario.cataloguePosition(item,0,8,true));
            else assertTrue(TrainingScenario.cataloguePosition(item,0,8,false).hindsight);
        }
        assertTrue(cases.get("AK-SHREWDNESS-SOURCE").getString("note").contains("AK-CALC-001–009"));
    }

    @Test public void beauty006CandidateMatchesAllOracleLeadsAndBothLegalContinuations() throws Exception {
        TrainingScenario root=TrainingScenario.cataloguePosition(catalogue().get("AK-BEAUTY-006"),0,8,true);
        JSONObject fit=root.document();
        assertEquals(0,root.leader);
        assertEquals(1,root.declarer);
        assertEquals(0,root.mode);
        assertEquals(6,root.level);
        assertEquals(new JSONArray(new long[]{TrainingScenario.cardMask("SJ S9 HT H8 D9 CQ CJ"),
            TrainingScenario.cardMask("S8 S7 HK HQ DK DQ CA"),TrainingScenario.cardMask("SQ ST HA H7 DA D8 D7")}).toString(),
            fit.getJSONArray("hands").toString());
        JSONObject analysis=root.at(new int[0],1,8,null);
        assertTrue(analysis.getBoolean("analysisExact"));
        assertEquals(1,analysis.getInt("analysisCount"));
        JSONArray options=analysis.getJSONArray("analysis");
        assertEquals(7,options.length());
        Map<Integer,Double> values=new HashMap<>();
        for(int i=0;i<options.length();i++){
            JSONObject row=options.getJSONObject(i);
            assertNull(values.put(row.getInt("card"),row.getDouble("mean")));
        }
        for(String card:new String[]{"CJ","CQ","SJ","S9","HT","H8","D9"})
            assertEquals(card,card.charAt(0)=='C'?0:1,values.get(TrainingScenario.cards(card)[0]),0.0);
        assertEquals(0.0,values.values().stream().mapToDouble(Double::doubleValue).min().getAsDouble(),0.0);
        assertEquals(1,root.variations().size());
        for(int[] line:new int[][]{root.recorded(),root.variations().get(0)}){
            assertEquals(21,line.length);
            JSONObject terminal=root.at(line,0,8,null);
            assertTrue(terminal.getBoolean("done"));
            assertEquals(0,terminal.getJSONArray("tricks").getInt(1));
        }
        int[] printed=root.recorded();
        printed[12]=TrainingScenario.cards("D8")[0];
        assertThrows(IllegalArgumentException.class,()->root.at(printed,0,8,null));
        System.out.println("AK-BEAUTY-006 JNI root=0 CJ=0 CQ=0 SJ=1 S9=1 HT=1 H8=1 D9=1; two terminal lines E=0; printed D8 rejected");
    }

    @Test public void calculation009ReplaysDiagramWithoutUsingThePrintedDiscardAsALead() throws Exception {
        TrainingScenario study=TrainingScenario.cataloguePosition(catalogue().get("AK-CALC-009"),0,8,true);
        int[] decision=TrainingScenario.cards("HQ HT HA DT DA D7");
        JSONObject before=study.at(decision,1,8,null);
        assertEquals(0,before.getInt("next"));
        assertTrue(before.getBoolean("analysisExact"));
        assertEquals(0,before.getLong("legal")&TrainingScenario.cardMask("H8"));
        assertNotEquals(0,before.getLong("legal")&TrainingScenario.cardMask("H9"));
        JSONObject terminal=study.at(study.recorded(),0,8,null);
        assertTrue(terminal.getBoolean("done"));
        assertEquals(8,terminal.getJSONArray("tricks").getInt(2));
        assertThrows(IllegalArgumentException.class,()->study.at(TrainingScenario.cards("HQ HT HA DT DA D7 H8"),0,8,null));
    }

    private static JSONObject unplayedArchive(TrainingAuction draw) throws Exception {
        try(ActivityController<TableActivity> source=Robolectric.buildActivity(TableActivity.class,study(draw,0,true)).setup()){
            return source.get().completedArchiveEntry();
        }
    }

    private static TrainingAuction editViaSetup(TrainingAuction deal) throws Exception {
        try(ActivityController<TrainingSetupActivity> activity=Robolectric.buildActivity(TrainingSetupActivity.class).setup()){
            TrainingSetupActivity setup=activity.get();
            View root=setup.getWindow().getDecorView();
            control(root,Spinner.class,"Источник").setSelection(1);
            control(root,Spinner.class,"Карты").setSelection(0);
            control(root,Spinner.class,"Начало").setSelection(1);
            for(int i=0;i<3;i++){
                ArrayList<String> hand=new ArrayList<>();
                for(int card=0;card<32;card++)if((deal.hands[i]&(1L<<card))!=0)hand.add(cardToken(card));
                control(root,EditText.class,"Осталось у игрока "+(i+1)).setText(String.join(" ",hand));
            }
            control(root,EditText.class,"Прикуп до торговли или распасов · по порядку")
                .setText(cardToken(deal.talon[0])+" "+cardToken(deal.talon[1]));
            press(setup,v->"Открыть стол".contentEquals(v.getText()));
            Intent started=Shadows.shadowOf(setup).getNextStartedActivity();
            assertNotNull(started);
            TrainingAuction edited=TrainingAuction.read(started.getStringExtra(TrainingScenario.AUCTION));
            assertArrayEquals(deal.hands,edited.hands);
            assertArrayEquals(deal.talon,edited.talon);
            return edited;
        }
    }

    private static String cardToken(int card){
        return "SHDC".substring(card/8,card/8+1)+"AKQJT987".charAt(card%8);
    }

    private static <T extends View> T control(View root,Class<T> cls,String description){
        T value=find(root,cls,v->TextUtils.equals(description,v.getContentDescription()));
        assertNotNull(description,value);
        return value;
    }

    private static void importViaActivity(byte[] bytes,String id) throws Exception {
        try(ActivityController<DealArchiveActivity> browser=Robolectric.buildActivity(DealArchiveActivity.class).setup()){
            DealArchiveActivity archive=browser.get();
            press(archive,v->"Загрузить файл раздачи".contentEquals(v.getText()));
            ShadowActivity shadow=Shadows.shadowOf(archive);
            ShadowActivity.IntentForResult request=shadow.getNextStartedActivityForResult();
            assertEquals(Intent.ACTION_OPEN_DOCUMENT,request.intent.getAction());
            Uri uri=Uri.parse("content://training-tests/explicit.json");
            Shadows.shadowOf(context().getContentResolver()).registerInputStream(uri,new ByteArrayInputStream(bytes));
            archive.onActivityResult(request.requestCode,Activity.RESULT_OK,new Intent().setData(uri));
            long stop=System.nanoTime()+TimeUnit.SECONDS.toNanos(7);
            Intent opened;
            do{
                idle();
                opened=shadow.getNextStartedActivity();
                if(opened!=null&&Intent.ACTION_OPEN_DOCUMENT.equals(opened.getAction()))continue;
                if(opened!=null)break;
                Thread.sleep(10);
            }while(System.nanoTime()<stop);
            assertNotNull(opened);
            assertEquals(id,opened.getStringExtra(TableActivity.ARCHIVE_ID));
        }
    }

    private static <T extends View> T find(View node,Class<T> cls,Predicate<T> filter){
        if(cls.isInstance(node)&&filter.test(cls.cast(node)))return cls.cast(node);
        if(node instanceof ViewGroup){
            ViewGroup group=(ViewGroup)node;
            for(int i=0;i<group.getChildCount();i++){
                T child=find(group.getChildAt(i),cls,filter);
                if(child!=null)return child;
            }
        }
        return null;
    }

    private static void press(Activity activity,Predicate<Button> select){
        Button b=find(activity.getWindow().getDecorView(),Button.class,select);
        assertNotNull(b);
        assertTrue(b.performClick());
        idle();
    }
}
