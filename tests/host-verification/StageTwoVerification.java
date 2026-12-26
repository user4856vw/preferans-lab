package org.preferanslab;

import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ToggleButton;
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
import org.robolectric.shadows.ShadowAlertDialog;

import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class StageTwoVerification {
    private static Context context(){return RuntimeEnvironment.getApplication();}
    private static SharedPreferences prefs(String name){return context().getSharedPreferences(name,0);}
    private static void tick(long ms){Shadows.shadowOf(Looper.getMainLooper()).idleFor(ms,TimeUnit.MILLISECONDS);}

    @Before public void initialize(){
        LabApplication.resources=new DeviceResources(context());
        for(String store:new String[]{TrainingScenario.STORE,TableActivity.SESSION,"table",DealArchive.STORE,
                "cardplay_stats_v1","competitive_rounds_v1"})
            assertTrue(prefs(store).edit().clear().commit());
        assertTrue(prefs("table").edit().putBoolean("pin_analysis",false).putBoolean("auto_forced",false).commit());
    }

    private static TrainingScenario seeded(long draw,long analysis,int count,int mode,int first,int dec,int seat,boolean open,int budget)
            throws JSONException {
        JSONObject data=TrainingScenario.empty("random",count==10?"generated-full":"generated-short","Parity",mode,0,6,
            first,dec,seat,budget,open).put("analysis",analysis);
        JSONObject nativeDraw=new JSONObject(TrainingScenario.randomHands(draw,count,mode,first,dec,0,6));
        for(String key:new String[]{"hands","discard","out","talon"})data.put(key,nativeDraw.get(key));
        return TrainingScenario.validate(data);
    }

    private static Intent tableIntent(TrainingScenario study) throws JSONException {
        return new Intent(context(),TableActivity.class).putExtra(TrainingScenario.EXTRA,study.document().toString());
    }

    @Test public void setupRoutesToGraphicalTableAndRejectsShortAuction() throws Exception {
        TrainingCardEditorChecks.run();
        try(ActivityController<TrainingSetupActivity> activity=Robolectric.buildActivity(TrainingSetupActivity.class).setup()){
            TrainingSetupActivity setup=activity.get();
            View root=setup.getWindow().getDecorView();
            Button resume=button(root,"Продолжить учебную позицию");
            assertEquals(View.GONE,resume.getVisibility());
            Spinner count=(Spinner)find(root,"Карт на руку");
            Spinner start=(Spinner)find(root,"Начало");
            Button launch=button(root,"Открыть стол");
            assertNotNull(count);assertNotNull(start);assertNotNull(launch);
            count.setSelection(2);
            start.setSelection(1);
            root.measure(View.MeasureSpec.makeMeasureSpec(500,View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(900,View.MeasureSpec.EXACTLY));
            root.layout(0,0,500,900);
            tick(10);
            assertFalse(launch.isEnabled());
            count.setSelection(9);start.setSelection(0);
            root.requestLayout();
            root.measure(View.MeasureSpec.makeMeasureSpec(500,View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(900,View.MeasureSpec.EXACTLY));
            root.layout(0,0,500,900);
            tick(10);
            assertTrue(launch.isEnabled());
            assertTrue(launch.performClick());
            Intent intent=Shadows.shadowOf(setup).getNextStartedActivity();
            assertNotNull(intent);
            assertEquals(TableActivity.class.getName(),intent.getComponent().getClassName());
            TrainingScenario expected=TrainingScenario.validate(new JSONObject(intent.getStringExtra(TrainingScenario.EXTRA)));
            assertFalse(expected.open);
            assertEquals(30,expected.actionCount());
            activity.pause().stop();
            expected.save(context(),TrainingScenario.DRAFT);
            activity.restart().start().resume();
            assertEquals(View.VISIBLE,resume.getVisibility());
        }
        verifyEditorOwnership();
    }

    private static void verifyEditorOwnership(){
        try(ActivityController<TrainingSetupActivity> activity=Robolectric.buildActivity(TrainingSetupActivity.class).setup()){
            View root=activity.get().getWindow().getDecorView();
            Spinner source=(Spinner)find(root,"Источник");
            source.setSelection(1);
            root.measure(View.MeasureSpec.makeMeasureSpec(500,View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(900,View.MeasureSpec.EXACTLY));
            root.layout(0,0,500,900);
            tick(10);
            EditText first=(EditText)find(root,"Осталось у игрока 1");
            EditText second=(EditText)find(root,"Осталось у игрока 2");
            EditText played=(EditText)find(root,"Разыграно в завершённых взятках");
            EditText history=(EditText)find(root,"История завершённых взяток · по порядку");
            Button launch=button(root,"Открыть стол");
            first.setText("SA");played.setText("HK");history.setText("HK");
            assertNull(played.getError());assertNull(history.getError());
            button(root,"Выбрать карты · Осталось у игрока 2").performClick();
            AlertDialog dialog=ShadowAlertDialog.getLatestAlertDialog();
            View dialogRoot=dialog.getWindow().getDecorView();
            ToggleButton occupied=(ToggleButton)find(dialogRoot,"A♠ · Занята: Осталось у игрока 1");
            assertNotNull(occupied);assertFalse(occupied.isEnabled());assertFalse(occupied.isChecked());
            ToggleButton free=(ToggleButton)find(dialogRoot,"7♣");
            assertNotNull(free);assertTrue(free.isEnabled());
            free.performClick();
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
            Shadows.shadowOf(Looper.getMainLooper()).idle();
            assertFalse(dialog.isShowing());
            assertEquals("C7",second.getText().toString());
            second.setText("C7 SA");
            assertNotNull(first.getError());assertNotNull(second.getError());assertFalse(launch.isEnabled());
            button(root,"Выбрать карты · Осталось у игрока 2").performClick();
            dialog=ShadowAlertDialog.getLatestAlertDialog();
            occupied=(ToggleButton)find(dialog.getWindow().getDecorView(),"A♠ · Занята: Осталось у игрока 1");
            assertTrue(occupied.isChecked());assertTrue(occupied.isEnabled());
            assertFalse(dialog.getButton(AlertDialog.BUTTON_POSITIVE).isEnabled());
            occupied.performClick();
            assertFalse(occupied.isChecked());assertFalse(occupied.isEnabled());
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).isEnabled());
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
            Shadows.shadowOf(Looper.getMainLooper()).idle();
            assertFalse(dialog.isShowing());
            assertEquals("C7",second.getText().toString());
            assertNull(first.getError());assertNull(second.getError());assertTrue(launch.isEnabled());
            first.setText("");
            button(root,"Выбрать карты · Осталось у игрока 2").performClick();
            dialog=ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(find(dialog.getWindow().getDecorView(),"A♠").isEnabled());
            dialog.dismiss();
            button(root,"Выбрать карты · История завершённых взяток · по порядку").performClick();
            dialog=ShadowAlertDialog.getLatestAlertDialog();
            ToggleButton historical=(ToggleButton)find(dialog.getWindow().getDecorView(),"K♥");
            assertTrue(historical.isEnabled());assertTrue(historical.isChecked());
            dialog.dismiss();
        }
    }

    @Test public void inheritedAndGraphicalPositionsAgreeAcrossCountsRolesAndContracts() throws Exception {
        Method legacy=TrainingActivity.class.getDeclaredMethod("position",long.class,long.class,int.class,int.class,
            boolean.class,int.class,boolean.class,int[].class,int.class,int.class);
        legacy.setAccessible(true);
        int comparisons=0;
        for(int count=1;count<=10;count++)for(int mode=0;mode<6;mode++)for(int viewer=0;viewer<3;viewer++){
            for(boolean open:new boolean[]{false,true}){
                TrainingScenario scenario=seeded(2026,825,count,mode,0,0,viewer,open,8);
                int[] line={};
                for(int step=0;step<Math.min(3,count*3);step++){
                    JSONObject a=legacy(legacy,count,mode,viewer,open,line,0,8);
                    JSONObject b=scenario.at(line,0,8,null);
                    assertEquals((a.getInt("next")-viewer+3)%3,b.getInt("next"));
                    assertEquals((a.getInt("leader")-viewer+3)%3,b.getInt("leader"));
                    assertEquals(a.getLong("legal"),b.getLong("legal"));
                    assertEquals(a.getLong("knownDead"),b.getLong("knownOut"));
                    assertEquals(a.getInt("taken"),b.getJSONArray("tricks").getInt((3-viewer)%3));
                    assertEquals(a.getJSONArray("table").toString(),b.getJSONArray("table").toString());
                    for(int i=0;i<3;i++){
                        assertEquals(a.getJSONArray("remaining").getInt((i+viewer)%3),b.getJSONArray("remaining").getInt(i));
                        assertEquals(a.getJSONArray("hands").optLong((i+viewer)%3,-1),b.getJSONArray("hands").optLong(i,-1));
                    }
                    int card;
                    if(a.optLong("legal")==0){
                        // Use the known open twin only to build a legal test trajectory.
                        a=legacy(legacy,count,mode,viewer,true,line,0,8);
                    }
                    card=Long.numberOfTrailingZeros(a.getLong("legal"));
                    line=plus(line,card);
                    comparisons++;
                }
            }
        }
        assertEquals(1080,comparisons);
    }

    @Test public void legacySampledEstimatesVotesZeroAndOpponentActionsAreReproduced() throws Exception {
        Method legacy=TrainingActivity.class.getDeclaredMethod("position",long.class,long.class,int.class,int.class,
            boolean.class,int.class,boolean.class,int[].class,int.class,int.class);
        legacy.setAccessible(true);
        int comparisons=0;
        for(int mode=0;mode<6;mode++)for(int viewer=0;viewer<3;viewer++)for(int budget:new int[]{8,32,128}){
            TrainingScenario scenario=seeded(2026,825,4,mode,0,0,viewer,false,budget);
            int[] line={};
            for(int step=0;step<6;step++){
                JSONObject current=scenario.at(line,0,budget,null);
                boolean own=current.getInt("next")==0;
                int action=own?1:2;
                JSONObject old=legacy(legacy,4,mode,viewer,false,line,action,budget);
                JSONObject updated=scenario.at(line,action,budget,null);
                int card=updated.getInt("recommendation");
                assertTrue(card>=0&&card<32);
                if(!own)assertEquals(old.getInt("botCard"),card);
                else{
                    assertEquals(old.getInt("recommended"),card);
                    JSONArray a=old.getJSONArray("analysis"),b=updated.getJSONArray("analysis");
                    assertEquals(a.length(),b.length());
                    assertEquals(Long.bitCount(current.getLong("legal")),b.length());
                    for(int i=0;i<a.length();i++){
                        JSONObject l=a.getJSONObject(i),r=b.getJSONObject(i);
                        for(String key:new String[]{"card","votes","zero"})assertEquals(key,l.getInt(key),r.getInt(key));
                        assertEquals(l.getDouble("mean"),r.getDouble("mean"),0.00001);
                    }
                    assertEquals(budget,updated.getInt("analysisCount"));
                    assertFalse(updated.getBoolean("analysisExact"));
                }
                line=plus(line,card);
                comparisons++;
            }
        }
        assertEquals(324,comparisons);
    }

    @Test public void exactOpeningValuesMatchIndependentEnumeratedEndgames() throws Exception {
        int compared=0,distinct=0;
        for(int seed=1;seed<=7;seed++)for(int mode=0;mode<6;mode++){
            TrainingScenario study=seeded(seed,0,3,mode,seed%3,(seed+1)%3,0,true,8);
            JSONObject root=study.at(new int[0],0,8,null);
            JSONArray hs=root.getJSONArray("hands");
            long[] hands={hs.getLong(0),hs.getLong(1),hs.getLong(2)};
            int leader=root.getInt("next"),dec=root.getInt("declarer");
            JSONObject analysed=study.at(new int[0],1,8,null);
            assertTrue(analysed.getBoolean("analysisExact"));
            assertEquals(1,analysed.getInt("analysisCount"));
            JSONArray moves=analysed.getJSONArray("analysis");
            HashSet<Integer> values=new HashSet<>();
            for(int i=0;i<moves.length();i++){
                JSONObject candidate=moves.getJSONObject(i);
                int c=candidate.getInt("card");
                long[] remainder=hands.clone();
                remainder[leader]^=1L<<c;
                int expected=oracle(remainder,new int[]{c},leader,dec,mode);
                assertEquals(expected,candidate.getInt("mean"));
                assertEquals(expected==0?1:0,candidate.getInt("zero"));
                values.add(expected);compared++;
            }
            if(values.size()>1)distinct++;
        }
        assertEquals(126,compared);assertTrue(distinct>0);
    }

    @Test public void historicalReplayValidatesLeadTricksAndPublicVoidClaims() throws Exception {
        TrainingScenario root=seeded(17,825,10,2,1,2,0,true,8);
        int[] line={};
        for(int i=0;i<8;i++){
            JSONObject frame=root.at(line,0,8,null);
            line=plus(line,Long.numberOfTrailingZeros(frame.getLong("legal")));
        }
        JSONObject expected=root.at(line,0,8,null);
        long played=0;
        for(int i=0;i<6;i++)played|=1L<<line[i];
        JSONObject snapshot=root.document().put("source","editor").put("sourceId","verified-prefix-fixture")
            .put("leader",expected.getInt("leader")).put("hands",expected.getJSONArray("hands"))
            .put("tricks",expected.getJSONArray("tricks")).put("played",played)
            .put("table",expected.getJSONArray("table")).put("prefix",new JSONArray(Arrays.copyOf(line,6)));
        TrainingScenario restored=TrainingScenario.validate(snapshot);
        JSONObject frame=restored.at(new int[0],0,8,null);
        for(String key:new String[]{"table","hands","tricks","remaining","legal","leader","last","next"})
            assertEquals(key,expected.get(key).toString(),frame.get(key).toString());
        long firstHand=expected.getJSONArray("hands").getLong(0);
        long impossibleVoid=255L<<(Long.numberOfTrailingZeros(firstHand)/8*8);
        reject(new JSONObject(snapshot.toString()).put("voids",new JSONArray(new long[]{impossibleVoid,0,0})));
        reject(new JSONObject(snapshot.toString()).put("played",played^Long.lowestOneBit(played)));
        reject(new JSONObject(snapshot.toString()).put("tricks",new JSONArray(new int[]{0,0,0})));
        reject(new JSONObject(snapshot.toString()).put("leader",(expected.getInt("leader")+1)%3));
        reject(new JSONObject(snapshot.toString()).put("out",1L));
        reject(without(snapshot,"table"));
        reject(new JSONObject(snapshot.toString()).put("mode",true));
        reject(new JSONObject(snapshot.toString()).put("schema","org.preferanslab.training-position/2"));
        JSONArray wrong=new JSONArray(expected.getJSONArray("hands").toString());
        wrong.put(1,wrong.getLong(1)|Long.lowestOneBit(firstHand));
        reject(new JSONObject(snapshot.toString()).put("hands",wrong));
    }

    @Test public void actorLocalAnalysisNeverUsesTheOtherTwoHands() throws Exception {
        int tested=0;
        for(int actor=0;actor<3;actor++)for(int mode:new int[]{2,4,5}){
            TrainingScenario source=seeded(31,42,4,mode,actor,0,actor,false,32);
            JSONObject alternate=source.document();
            JSONArray hands=alternate.getJSONArray("hands");
            int left=(actor+1)%3,right=(actor+2)%3;
            long swap=hands.getLong(left);
            hands.put(left,hands.getLong(right)).put(right,swap);
            TrainingScenario sibling=TrainingScenario.validate(alternate);
            JSONObject a=source.at(new int[0],1,32,null), b=sibling.at(new int[0],1,32,null);
            assertEquals(a.getJSONArray("analysis").toString(),b.getJSONArray("analysis").toString());
            assertEquals(a.getInt("recommendation"),b.getInt("recommendation"));
            assertTrue(a.getJSONArray("hands").isNull(1));assertTrue(a.getJSONArray("hands").isNull(2));
            assertEquals("",source.publicSeed);
            assertThrows(java.io.IOException.class,()->source.export());
            assertThrows(JSONException.class,()->source.perspective(left,false));
            TrainingScenario revealed=source.perspective(actor,true);
            assertTrue(revealed.hindsight);
            assertEquals(a.getJSONArray("analysis").toString(),revealed.at(new int[0],3,32,null).getJSONArray("analysis").toString());
            tested++;
        }
        assertEquals(9,tested);
    }

    @Test public void auctionPreservesTheDealAcrossPerspectiveAndSupportsRaspasConventions() throws Exception {
        for(int convention=0;convention<3;convention++)for(int viewer=0;viewer<3;viewer++){
            TrainingAuction closed=TrainingAuction.create(false,viewer,convention,1,8,"",null,null);
            TrainingAuction open=TrainingAuction.create(true,viewer,convention,1,8,"184",null,null);
            assertEquals("",closed.publicSeed);
            assertEquals("184",open.publicSeed);
            assertEquals((1-viewer+3)%3,open.leader);
            JSONObject published=auction(open,new int[0],new int[0],0,-1,new int[0],0);
            JSONObject hidden=auction(closed,new int[0],new int[0],0,-1,new int[0],0);
            assertEquals(open.hands[0],published.getJSONArray("hands").getLong(0));
            assertNull(hidden.optJSONArray("hands"));
            assertEquals(0,hidden.getLong("talon"));
            TrainingAuction reference=TrainingAuction.create(true,0,convention,1,8,"184",null,null);
            assertEquals(reference.hands[viewer],open.hands[0]);
            assertArrayEquals(reference.talon,open.talon);

            int[] line={};
            TrainingScenario direct=seeded(184,0,10,-1,1,0,viewer,true,8);
            if(convention!=0)direct=TrainingScenario.validate(direct.document().put("profile",convention));
            for(int step=0;step<=30;step++){
                JSONObject a=auction(open,new int[]{-1,-1,-1},line,0,-1,new int[0],0);
                JSONObject b=direct.at(line,0,8,null);
                assertTrue(a.getBoolean("raspas"));
                for(String key:new String[]{"hands","tricks","next","table","talonCard","done"})
                    assertEquals(key,a.get(key).toString(),b.get(key).toString());
                if(step==30){assertTrue(a.has("settlement"));break;}
                if(step==0){
                    JSONObject assessment=direct.at(line,1,8,null);
                    JSONArray legal=assessment.getJSONArray("analysis");
                    assertEquals(0,assessment.getInt("analysisCount"));
                    assertEquals(Long.bitCount(b.getLong("legal")),legal.length());
                    int best=-1,priority=-1;
                    for(int i=0;i<legal.length();i++){
                        JSONObject row=legal.getJSONObject(i);
                        if(row.getInt("heuristic")>priority){priority=row.getInt("heuristic");best=row.getInt("card");}
                    }
                    assertEquals(best,assessment.getInt("recommendation"));
                }
                line=plus(line,Long.numberOfTrailingZeros(b.getLong("legal")));
            }
        }
    }

    @Test public void completeOrdinaryAuctionRestoresWithoutAdvancingOrWritingCompetition() throws Exception {
        TrainingAuction setup=TrainingAuction.create(true,0,0,0,8,"42",null,null);
        JSONObject contract=auction(setup,new int[]{0,-1,-1},new int[0],0,-1,new int[0],0);
        assertEquals(1,contract.getInt("phase"));
        long own=contract.getLong("own");
        long dead=Long.lowestOneBit(own);
        dead|=Long.lowestOneBit(own^dead);
        JSONObject pre=auction(setup,new int[]{0,-1,-1},new int[0],dead,0,new int[]{1,1},0);
        assertEquals(2,pre.getInt("phase"));
        JSONObject saved=new JSONObject().put("bids",new JSONArray(new int[]{0,-1,-1})).put("defence",new JSONArray(new int[]{1,1}))
            .put("discard",dead).put("declared",0).put("selected",0).put("path",new JSONArray()).put("variants",new JSONArray())
            .put("replayed",false).put("counted",false).put("autoUsed",true).put("hintUsed",false);
        Intent resume=new Intent(context(),TableActivity.class).putExtra(TrainingScenario.AUCTION,setup.document(saved).toString());
        try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,resume).setup()){
            TableActivity table=activity.get();
            assertTrue(table.paused);
            tick(3000);
            assertEquals(pre.getLong("own"),table.model.getLong("own"));
            assertEquals(pre.getLong("legal"),table.model.getLong("legal"));
            assertEquals(0,table.path.size());
            assertFalse(prefs(TableActivity.SESSION).contains("state"));
        }
    }

    @Test public void graphicalBranchesSurviveRotationAndProcessRecreationWithoutChangingCompetition() throws Exception {
        assertTrue(prefs(TableActivity.SESSION).edit().putString("state","existing private bytes").commit());
        TrainingScenario root=seeded(74,5,4,5,0,0,0,true,8);
        JSONObject original=root.document();
        int a,b;
        try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,tableIntent(root)).setup()){
            TableActivity table=activity.get();
            long legal=table.model.getLong("legal");
            a=Long.numberOfTrailingZeros(legal);b=Long.numberOfTrailingZeros(legal&(legal-1));
            table.tap(a);assertArrayEquals(new int[]{a},table.moves());
            table.rewind();assertArrayEquals(new int[0],table.moves());
            table.tap(b);assertArrayEquals(new int[]{b},table.moves());
            Configuration landscape=new Configuration(table.getResources().getConfiguration());
            landscape.orientation=Configuration.ORIENTATION_LANDSCAPE;
            landscape.screenWidthDp=844;landscape.screenHeightDp=390;landscape.fontScale=1.5f;
            table.onConfigurationChanged(landscape);
            assertArrayEquals(new int[]{b},table.moves());
            assertNotNull(table.board.getContentDescription());
            assertNotNull(button(table.getWindow().getDecorView(),"Позиция и варианты"));
            table.rewind();
        }
        TrainingScenario checkpoint=TrainingScenario.read(context(),TrainingScenario.DRAFT);
        TrainingScenario portable=TrainingScenario.fromPortable(checkpoint.export());
        assertEquals(original.getJSONArray("hands").toString(),portable.document().getJSONArray("hands").toString());
        assertEquals(2,portable.variations().size());
        assertTrue(portable.hindsight);
        try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,tableIntent(portable)).setup()){
            TableActivity table=activity.get();
            assertEquals(new HashSet<>(Arrays.asList(a,b)),table.branches.get("[]"));
            table.replayCard(a);assertArrayEquals(new int[]{a},table.moves());
            table.rewind();table.replayCard(b);assertArrayEquals(new int[]{b},table.moves());
            assertEquals("existing private bytes",prefs(TableActivity.SESSION).getString("state",null));
            assertTrue(prefs("competitive_rounds_v1").getAll().isEmpty());
            assertTrue(new DealArchive(context()).list().isEmpty());
        }
    }

    @Test public void cancelledAndRewoundDecisionsDoNotPublishStaleState() throws Exception {
        TrainingScenario root=seeded(813,5,5,2,0,0,0,true,8);
        assertThrows(IllegalArgumentException.class,()->root.at(new int[0],1,8,new AtomicBoolean(true)));
        try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,tableIntent(root)).setup()){
            TableActivity table=activity.get();
            table.tap(Long.numberOfTrailingZeros(table.model.getLong("legal")));
            CountDownLatch gate=new CountDownLatch(1);
            CountDownLatch drained=new CountDownLatch(1);
            table.worker.submit(()->{try{gate.await(5,TimeUnit.SECONDS);}catch(InterruptedException e){Thread.currentThread().interrupt();}});
            try{
                table.compute(1);
                assertTrue(table.busy);
                TableActivity.DecisionTrace trace=table.lastDecision;
                table.rewind();
                assertArrayEquals(new int[0],table.moves());
                table.worker.submit(drained::countDown);
                gate.countDown();
                assertTrue(drained.await(5,TimeUnit.SECONDS));
                tick(1);
                assertFalse(table.busy);
                assertEquals(0,trace.accepted);
                assertEquals(0,trace.nativeStartedNanos);
                assertArrayEquals(new int[0],table.moves());
            }finally{gate.countDown();}
        }
    }

    @Test public void cataloguePositionsReplayAllRecordedCardsWithoutInventingMissingCases() throws Exception {
        String data=new String(Files.readAllBytes(Path.of("app/src/main/assets/training-library.json")),StandardCharsets.UTF_8);
        JSONArray catalogue=new JSONArray(data);
        HashSet<String> ids=new HashSet<>();
        int playable=0, recorded=0, auctions=0;
        for(int i=0;i<catalogue.length();i++){
            JSONObject item=catalogue.getJSONObject(i);
            String id=item.getString("id");
            assertTrue("Duplicate "+id,ids.add(id));
            try{
                if(item.has("auction")){
                    TrainingAuction pre=TrainingAuction.cataloguePosition(item,1,8,false);
                    JSONObject views=auction(pre,new int[0],new int[0],0,-1,new int[0],0);
                    assertEquals(0,views.getInt("phase"));
                    assertEquals(pre.hands[0],views.getLong("own"));
                    auctions++;
                }
                if(!item.has("hands"))continue;
                TrainingScenario scenario=TrainingScenario.cataloguePosition(item,1,8,false);
                assertNotNull(scenario.at(scenario.cursor(),0,8,null));
                playable++;
                recorded+=scenario.recorded().length;
            }catch(RuntimeException|JSONException failure){throw new AssertionError(id,failure);}
        }
        assertEquals(159,playable);
        assertEquals(6,auctions);
        assertTrue(recorded>200);
        assertTrue(ids.containsAll(Arrays.asList("AK-BEAUTY-006","AK-BEAUTY-009/A","AK-BEAUTY-009/B","AK-B-015",
            "AK-R-014a/early-exhaustive","AK-SHREWDNESS-SOURCE","LIT-003","GLOSSARY-RUFF","EXPERIMENT-R014a")));
    }

    @Test public void namedGlossaryCollectionUsesTheTableAndPreservesLegacyCounters() throws Exception {
        SharedPreferences oldStats=prefs("cardplay_stats_v1");
        assertTrue(oldStats.edit().putLong("training/open/moves",19).putLong("training/closed/sessions",11)
            .putLong("auto/results/5/games",3).commit());
        java.util.Map<String,?> history=oldStats.getAll();
        TrainingScenario random=seeded(71,5,4,0,0,1,0,true,8);
        TrainingScenario glossary=TrainingScenario.validate(random.document().put("source","glossary")
            .put("sourceId","exercise provenance").put("title","Exercise sample").put("note","Source note"));
        try(ActivityController<TableActivity> activity=Robolectric.buildActivity(TableActivity.class,tableIntent(glossary)).setup()){
            TableActivity table=activity.get();
            table.tap(Long.numberOfTrailingZeros(table.model.getLong("legal")));
            assertEquals(1,table.moves().length);
            assertTrue(button(table.getWindow().getDecorView(),"Позиция и варианты").performClick());
            AlertDialog menu=ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(menu.getListView().performItemClick(menu.getListView().getChildAt(0),0,0));
            AlertDialog save=ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(save.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
        }
        try(ActivityController<TrainingSetupActivity> activity=Robolectric.buildActivity(TrainingSetupActivity.class).setup()){
            TrainingSetupActivity setup=activity.get();
            assertTrue(button(setup.getWindow().getDecorView(),"Мои коллекции").performClick());
            AlertDialog collection=ShadowAlertDialog.getLatestAlertDialog();
            assertTrue(collection.getListView().performItemClick(collection.getListView().getChildAt(0),0,0));
            Intent intent=Shadows.shadowOf(setup).getNextStartedActivity();
            assertEquals(TableActivity.class.getName(),intent.getComponent().getClassName());
            TrainingScenario reopened=TrainingScenario.validate(new JSONObject(intent.getStringExtra(TrainingScenario.EXTRA)));
            assertEquals(glossary.sourceId,reopened.sourceId);
            assertEquals(glossary.note,reopened.note);
            assertEquals(1,reopened.cursor().length);
            assertEquals(1,reopened.variations().size());
        }
        assertEquals(history,oldStats.getAll());
    }

    @Test public void specifiedWhistProducesAnIsolatedScoreForAFullContract() throws Exception {
        TrainingScenario source=seeded(12,44,10,3,0,0,1,true,8);
        TrainingScenario study=TrainingScenario.validate(source.document().put("whistMask",6));
        reject(source.document().put("whistMask",1));
        reject(source.document().put("whistMask",0));
        reject(seeded(12,44,10,5,0,0,0,true,8).document().put("whistMask",2));
        int[] line={};
        for(int i=0;i<30;i++){
            JSONObject frame=study.at(line,0,8,null);
            assertEquals(3,frame.getInt("whistMask"));
            assertFalse(frame.has("trainingScore"));
            line=plus(line,Long.numberOfTrailingZeros(frame.getLong("legal")));
        }
        JSONObject outcome=study.at(line,0,8,null);
        assertTrue(outcome.getBoolean("done"));
        JSONObject score=outcome.getJSONObject("trainingScore");
        assertEquals(3,score.getJSONArray("pool").length());
        assertEquals(3,score.getJSONArray("mountain").length());
        assertEquals(3,score.getJSONArray("whists").length());
        assertTrue(prefs("competitive_rounds_v1").getAll().isEmpty());
        assertFalse(prefs(TableActivity.SESSION).contains("state"));
    }

    @Test public void malformedTrainingFileCannotBecomeCompetitiveOrExposeBlindSeed() throws Exception {
        TrainingScenario study=TrainingScenario.random(3,5,0,6,0,0,0,8,false,"");
        assertThrows(JSONException.class,()->TrainingScenario.fromPortable(study.document().toString().getBytes(StandardCharsets.UTF_8)));
        assertThrows(JSONException.class,()->TrainingScenario.random(3,5,0,6,0,0,0,8,false,"2026"));
        TrainingScenario open=study.perspective(0,true);
        assertThrows(JSONException.class,()->TrainingScenario.fromPortable(
            ("{\"schema\":\"duplicate\","+new String(open.export(),StandardCharsets.UTF_8).substring(1)).getBytes(StandardCharsets.UTF_8)));
        assertThrows(JSONException.class,()->TrainingScenario.fromPortable(
            open.document().put("snapshot","private").toString().getBytes(StandardCharsets.UTF_8)));
        assertThrows(JSONException.class,()->PortableDeal.decode(open.export()));
        assertFalse(prefs(TableActivity.SESSION).contains("state"));
    }

    private static JSONObject without(JSONObject j,String key)throws JSONException{
        JSONObject clone=new JSONObject(j.toString());clone.remove(key);return clone;
    }

    private static void reject(JSONObject wrong){
        assertThrows(Exception.class,()->TrainingScenario.validate(wrong));
    }

    private static JSONObject legacy(Method m,int count,int mode,int viewer,boolean open,int[] path,int action,int budget) throws Exception{
        return new JSONObject((String)m.invoke(null,2026L,825L,count,Math.min(mode,4),mode==5,viewer,open,path,budget,action));
    }

    private static JSONObject auction(TrainingAuction a,int[] bids,int[] line,long dead,int bid,int[] whists,int action) throws JSONException{
        return new JSONObject(TrainingAuction.statePolicy(a.hands,a.talon,a.analysis,a.leader,bids,dead,bid,whists,line,8,a.open,action,a.profile,false,a.opponentPolicy));
    }

    private static int[] plus(int[] a,int c){int[] line=Arrays.copyOf(a,a.length+1);line[line.length-1]=c;return line;}

    private static int oracle(long[] hands,int[] trick,int lead,int dec,int mode){
        int next=(lead+trick.length)%3;
        if(trick.length==0&&(hands[0]|hands[1]|hands[2])==0)return 0;
        boolean max=(next==dec)!=(mode==5);
        int optimum=max?-1:11;
        for(int c=0;c<32;c++){
            if((hands[next]&(1L<<c))==0)continue;
            if(trick.length!=0&&c/8!=trick[0]/8){
                if((hands[next]&(255L<<(8*(trick[0]/8))))!=0)continue;
                if(mode<4&&c/8!=mode&&(hands[next]&(255L<<(8*mode)))!=0)continue;
            }
            long[] rest=hands.clone();rest[next]^=1L<<c;
            int value;
            if(trick.length==2){
                int[] cards={trick[0],trick[1],c};
                int winning=0;
                for(int i=1;i<3;i++){
                    int a=cards[i],b=cards[winning];
                    if(a/8==b/8?a<b:a/8==mode)winning=i;
                }
                int winner=(lead+winning)%3;
                value=(winner==dec?1:0)+oracle(rest,new int[0],winner,dec,mode);
            }else value=oracle(rest,plus(trick,c),lead,dec,mode);
            optimum=max?Math.max(optimum,value):Math.min(optimum,value);
        }
        return optimum;
    }

    private static View find(View view,String description){
        if(description.contentEquals(view.getContentDescription()==null?"":view.getContentDescription()))return view;
        if(view instanceof ViewGroup)for(int i=0;i<((ViewGroup)view).getChildCount();i++){
            View child=find(((ViewGroup)view).getChildAt(i),description);
            if(child!=null)return child;
        }
        return null;
    }

    private static Button button(View view,String label){
        if(view instanceof Button&&label.contentEquals(((Button)view).getText()))return (Button)view;
        if(view instanceof ViewGroup)for(int i=0;i<((ViewGroup)view).getChildCount();i++){
            Button child=button(((ViewGroup)view).getChildAt(i),label);
            if(child!=null)return child;
        }
        return null;
    }
}
