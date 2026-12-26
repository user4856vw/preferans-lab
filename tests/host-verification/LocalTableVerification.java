package org.preferanslab;

import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Looper;
import android.widget.CheckBox;
import android.widget.Spinner;
import android.view.View;
import java.util.Arrays;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.After;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class LocalTableVerification {
    ActivityController<TableActivity> controller;
    SharedPreferences prefs(String name){
        return RuntimeEnvironment.getApplication().getSharedPreferences(name,0);
    }
    void reset() {
        prefs("table").edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        prefs("words").edit().clear().commit();
        prefs(TableActivity.SESSION).edit().clear().commit();
    }
    TableActivity open(boolean competitive,boolean fullOpen) {
        LabApplication.resources=new DeviceResources(RuntimeEnvironment.getApplication());
        Intent intent=new Intent(RuntimeEnvironment.getApplication(),TableActivity.class);
        intent.putExtra("competitive",competitive).putExtra(TableActivity.OPEN_TRAINING,fullOpen);
        controller=Robolectric.buildActivity(TableActivity.class,intent).setup();
        return controller.get();
    }
    @After public void close() {
        if(controller!=null){controller.pause().stop().destroy();controller=null;}
    }
    void tick(int ms){
        Shadows.shadowOf(Looper.getMainLooper()).idleFor(ms,TimeUnit.MILLISECONDS);
    }
    void waitUntil(TableActivity t,BooleanSupplier condition)throws Exception{
        long deadline=System.nanoTime()+TimeUnit.SECONDS.toNanos(25);
        while(!condition.getAsBoolean()&&System.nanoTime()<deadline){tick(25);Thread.sleep(4);}
        assertTrue("current phase="+t.phase()+" state="+t.status.getText()+" / "+t.detail.getText(),condition.getAsBoolean());
    }
    void pickup(TableActivity t){
        t.seed=2026120603L;t.analysis=123;t.leader=0;t.paused=true;t.hold=false;
        t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));
        t.defence.clear();t.path.clear();t.discard=t.selected=0;t.declared=-1;
        t.adviceLog=new JSONArray();t.load();
        assertEquals(1,t.phase());
        t.selected=Long.lowestOneBit(t.model.optLong("own"));
        t.render();
    }
    JSONObject logged(TableActivity t,String kind){
        for(int i=0;i<t.adviceLog.length();i++){
            JSONObject row=t.adviceLog.optJSONObject(i);
            if(kind.equals(row.optString("kind")))return row.optJSONObject("payload");
        }
        throw new AssertionError("Missing "+kind+" in "+t.adviceLog);
    }

    @Test public void pickupAndDeclarationIndependentOfVisibility()throws Exception{
        reset();
        TableActivity t=open(true,false);
        assertEquals(TableActivity.ADVICE_FULL,t.autoAdviceMode);
        // PF-STRATEGY-001 through the actual Java request/validation/JNI boundary.
        long twelve=51415852L|24576L,allowed=((1L<<26)-1)&~(1L<<15);
        PickupAdvisor.Request earlier=null;
        for(int budget:new int[]{8,32,128}){
            PickupAdvisor.Request request=new PickupAdvisor.Request(twelve,0,allowed,1,4532525850140859205L,budget);
            assertFalse(request.equals(earlier));earlier=request;
            JSONObject exact=request.calculate(new java.util.concurrent.atomic.AtomicBoolean());
            assertEquals(budget,exact.getInt("worlds"));assertEquals(budget,exact.getInt("uniqueWorlds"));
            assertEquals(budget,exact.getInt("successes"));assertEquals(13,exact.getInt("recommendedBid"));
            assertEquals(12L,exact.getLong("recommendedDiscard"));
        }
        long pair=0;
        int bid=-1;
        for(int visibility:new int[]{2,1,0}){
            pickup(t);
            t.settings();
            Spinner spinner=t.settingsDialog.findViewById(R.id.settings_auto_advice);
            spinner.setSelection(visibility);
            t.settingsDialog.getButton(-1).performClick();
            tick(1);
            assertEquals(visibility,prefs("table").getInt(TableActivity.AUTO_ADVICE_MODE,-1));
            assertEquals(visibility,t.autoAdviceMode);
            long required=t.selected;
            t.setAuto(true);
            waitUntil(t,()->t.detail.getText().toString().startsWith("Рекомендуемый снос")||
                visibility==0&&t.adviceLog.length()>0);
            JSONObject pickup=logged(t,"auto-discard");
            assertEquals(1,t.phase());
            assertEquals(0,t.discard);
            assertEquals(required,pickup.getLong("recommendedDiscard")&required);
            assertEquals(visibility!=0,t.side.getVisibility()==View.VISIBLE);
            assertEquals(visibility==2,t.detail.getText().toString().contains("Выполнений контракта в выборке"));
            if(visibility!=0)assertTrue(t.detail.getText().toString().contains(t.names(pickup.getLong("recommendedDiscard")).trim()));
            waitUntil(t,()->t.phase()==3);
            assertEquals(-1,t.declared);
            JSONObject declaration=logged(t,"auto-declaration");
            assertEquals(t.discard,pickup.getLong("recommendedDiscard"));
            assertEquals(t.discard,declaration.getLong("recommendedDiscard"));
            assertEquals(pickup.getInt("recommendedBid"),declaration.getInt("recommendedBid"));
            assertEquals(t.samples,pickup.getInt("worlds"));assertEquals(t.samples,declaration.getInt("worlds"));
            assertEquals(t.samples,pickup.getJSONObject("result").getInt("uniqueWorlds"));
            assertEquals(PickupAdvisor.POLICY,declaration.getJSONObject("result").getString("policy"));
            assertEquals(visibility!=0,t.detail.getText().toString().startsWith("Рекомендуемый контракт"));
            assertEquals(visibility==2,t.detail.getText().toString().contains("Выполнений контракта в выборке"));
            waitUntil(t,()->t.declared>=0);
            assertTrue(t.actionCache.get("auto").performClick());
            assertEquals(declaration.getInt("recommendedBid"),t.declared);
            assertFalse(t.auto);
            if(pair==0){pair=t.discard;bid=t.declared;}
            else{assertEquals(pair,t.discard);assertEquals(bid,t.declared);}
        }
        close();
        TableActivity reopened=open(true,false);
        assertEquals(TableActivity.ADVICE_OFF,reopened.autoAdviceMode);
        assertEquals(pair,reopened.discard);assertEquals(bid,reopened.declared);
    }

    @Test public void stopCancelsQueuedWorkAndPreventsDelayedDeclaration()throws Exception{
        reset();TableActivity t=open(true,false);pickup(t);
        CountDownLatch gate=new CountDownLatch(1);
        t.worker.submit(()->{try{gate.await(10,TimeUnit.SECONDS);}catch(InterruptedException e){Thread.currentThread().interrupt();}});
        try{
            t.setAuto(true);t.compute(1);
            TableActivity.DecisionTrace trace=t.lastDecision;
            assertTrue(t.busy);
            t.actionCache.get("auto").performClick();
            assertFalse(t.auto);assertFalse(t.busy);assertEquals(1,t.phase());
            gate.countDown();
            t.worker.submit(()->{}).get(5,TimeUnit.SECONDS);
            tick(1000);
            assertEquals(0,trace.nativeStartedNanos);assertEquals(0,t.discard);assertEquals(-1,t.declared);
        }finally{gate.countDown();}
        t.setAuto(true);
        waitUntil(t,()->t.phase()==3);
        assertTrue(t.detail.getText().toString().startsWith("Рекомендуемый контракт"));
        long confirmed=t.discard;
        t.actionCache.get("auto").performClick();
        tick(3000);
        assertFalse(t.auto);assertFalse(t.busy);assertTrue(t.paused);
        assertEquals(3,t.phase());assertEquals(confirmed,t.discard);assertEquals(-1,t.declared);
        t.declareContract(0);
        assertEquals(0,t.declared);
    }

    @Test public void openAndClosedTrainingOfferAllStartsAndKeepTheirView()throws Exception{
        reset();
        for(boolean show:new boolean[]{false,true}){
            TableActivity t=open(false,show);
            assertEquals(show,t.openTraining());
            assertTrue(t.actions.indexOfChild(t.actionCache.get("auction"))>=0);
            assertTrue(t.actions.indexOfChild(t.actionCache.get("practice_pass"))>=0);
            t.actionCache.get("auction").performClick();
            assertEquals(show,t.openTraining());assertTrue(t.auctionMode());
            assertEquals(show,t.model.optJSONArray("hands")!=null);
            assertTrue(t.trainingHelp.getText().toString().contains("Пас"));
            t.actionCache.get("pass").performClick();
            assertEquals(Integer.valueOf(-1),t.auction.get(0));
            t.fresh(false);
            t.actionCache.get("practice_pass").performClick();
            assertTrue(t.raspas());assertTrue(t.playing());
            assertEquals(show,!t.model.getJSONArray("hands").isNull(1));
            assertEquals(show,!t.model.getJSONArray("hands").isNull(2));
            assertEquals(1,t.board.talonCards().length);
            assertTrue(t.trainingHelp.getText().toString().contains("Старайтесь брать меньше взяток"));
            t.fresh(false);
            t.mode=0;t.load();
            assertTrue(t.selecting());assertFalse(t.auctionMode());
            assertEquals(show,t.model.optJSONArray("hands")!=null);
            assertTrue(t.trainingHelp.getText().toString().contains("подтвердите снос"));
            close();
        }
    }

    @Test public void auctionWhistAndCardAdviceDriveTheirMoves()throws Exception{
        reset();TableActivity t=open(false,true);
        t.seed=2026120603L;t.analysis=123;t.leader=0;
        t.startPracticeAuction(false);
        int expected=t.read(1).getInt("recommendation");
        t.setAuto(true);
        waitUntil(t,()->t.detail.getText().toString().startsWith("Рекомендуемая заявка"));
        assertTrue(t.detail.getText().toString().contains(t.bidName(expected)));
        waitUntil(t,()->!t.auction.isEmpty());
        assertEquals(expected,t.auction.get(0).intValue());
        t.setAuto(false);
        t.seed=2026120603L;t.leader=1;t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));
        t.defence.clear();t.defence.add(1);t.path.clear();t.declared=-1;t.discard=0;t.load();
        assertEquals(4,t.phase());assertEquals(0,t.next());
        expected=t.read(1).getInt("recommendation");
        t.setAuto(true);
        waitUntil(t,()->t.detail.getText().toString().startsWith("Рекомендуемая заявка"));
        assertTrue(t.detail.getText().toString().contains(expected==1?"Вист":"Пас"));
        waitUntil(t,()->t.defence.size()==2);
        assertEquals(expected,t.defence.get(1).intValue());
        t.setAuto(false);
        t.fresh(false);t.leader=0;t.mode=4;t.load();
        long first=Long.lowestOneBit(t.model.optLong("own"));
        t.discard=first|Long.lowestOneBit(t.model.optLong("own")&~first);t.load();
        JSONObject exact=t.read(1);
        assertTrue(exact.getBoolean("analysisExact"));assertEquals(1,exact.getInt("analysisCount"));
        expected=exact.getInt("recommendation");
        t.setAuto(true);
        waitUntil(t,t::currentAdvice);
        assertEquals(expected,t.adviceCard);
        assertTrue(t.detail.getText().toString().startsWith("Рекомендуемый ход"));
        waitUntil(t,()->!t.path.isEmpty());
        assertEquals(expected,t.path.get(0).intValue());
    }

    @Test public void equivalentMovesAreOptionalAndUseSeededPublicMasks()throws Exception{
        reset();TableActivity t=open(false,false);
        assertFalse(t.autoEquivalent);
        t.paused=true;t.leader=2;t.mode=4;
        int lead=-1,expected=-1;
        for(long seed=2026120900L;lead<0&&seed<2026120964L;seed++){
            t.seed=seed;t.analysis=123;t.discard=0;t.path.clear();t.load();
            long own=t.model.optLong("own"),first=Long.lowestOneBit(own);
            t.discard=first|Long.lowestOneBit(own&~first);
            for(int actual=0;actual<32;actual++){
                try{
                    JSONObject m=new JSONObject(TableActivity.state(seed,t.analysis,2,4,t.discard,new int[]{actual},8,false,0));
                    int chosen=EquivalentCards.choose(m.optLong("legal"),m.optLong("own"),t.discard,1L<<actual,t.analysis);
                    if(chosen>=0){lead=actual;expected=chosen;break;}
                }catch(IllegalArgumentException notLegal){}
            }
        }
        assertTrue("no reachable fixture",lead>=0);
        t.path.add(lead);t.paused=false;t.load();
        tick(1000);
        assertEquals(1,t.path.size());
        t.settings();
        CheckBox equivalent=t.settingsDialog.findViewById(R.id.settings_equivalent);
        assertFalse(equivalent.isChecked());
        equivalent.setChecked(true);
        t.settingsDialog.getButton(-1).performClick();
        tick(1);
        assertTrue(prefs("table").getBoolean("auto_equivalent",false));
        assertEquals(expected,t.equivalentManualCard());
        waitUntil(t,()->t.path.size()>1);
        assertEquals(expected,t.path.get(1).intValue());
        assertEquals(expected,logged(t,"automatic-equivalent").getInt("recommendation"));
        assertFalse(t.auto);assertFalse(t.usedAuto);assertFalse(t.usedHint);
    }

    @Test public void wholeRaspasDealAgreesAcrossVisibilityModes()throws Exception{
        reset();
        TableActivity t=open(false,false);
        java.util.List<Integer> expected=null;
        for(int visibility:new int[]{2,1,0}){
            prefs("table").edit().putInt(TableActivity.AUTO_ADVICE_MODE,visibility).putInt("auto_speed",0).commit();
            t.autoSpeed=0;t.fresh(false);t.seed=1234;t.analysis=5678;t.leader=0;
            t.startPracticeAuction(true);
            assertEquals(visibility,t.autoAdviceMode);
            java.util.Map<Integer,Integer> seen=new java.util.HashMap<>();
            android.text.TextWatcher observer=new android.text.TextWatcher(){
                public void beforeTextChanged(CharSequence value,int start,int count,int after){}
                public void onTextChanged(CharSequence value,int start,int before,int count){
                    if(t.auto&&t.currentAdvice()&&(value.toString().startsWith("Рекомендуемый ход")||
                        value.toString().startsWith("Обязательный ход")))seen.put(t.path.size(),t.adviceCard);
                }
                public void afterTextChanged(android.text.Editable value){}
            };
            t.detail.addTextChangedListener(observer);
            t.setAuto(true);
            waitUntil(t,t::done);
            t.detail.removeTextChangedListener(observer);
            assertEquals(30,t.path.size());
            assertEquals(visibility==0?0:10,seen.size());
            for(java.util.Map.Entry<Integer,Integer> move:seen.entrySet())
                assertEquals(move.getValue(),t.path.get(move.getKey()));
            assertTrue(logged(t,"automatic-forced").getInt("recommendation")>=0);
            if(expected==null)expected=new java.util.ArrayList<>(t.path);
            else assertEquals(expected,t.path);
        }
    }

    @Test public void mandatorySingleLegalCardStillRunsWithoutRecommendationWork()throws Exception{
        reset();
        prefs("table").edit().remove("auto_forced").commit();
        TableActivity t=open(false,false);
        assertTrue(t.autoForced);
        t.leader=2;t.mode=0;t.paused=true;int lead=-1,forced=-1;
        for(long seed=2026120900L;lead<0&&seed<2026120964L;seed++){
            t.seed=seed;t.analysis=123;t.discard=0;t.path.clear();t.load();
            long twelve=t.model.optLong("own"),first=Long.lowestOneBit(twelve);
            t.discard=first|Long.lowestOneBit(twelve&~first);
            for(int actual=0;actual<32;actual++){
                try{
                    JSONObject m=new JSONObject(TableActivity.state(seed,t.analysis,2,0,t.discard,new int[]{actual},8,false,0));
                    if(Long.bitCount(m.optLong("legal"))==1){
                        lead=actual;forced=Long.numberOfTrailingZeros(m.optLong("legal"));break;
                    }
                }catch(IllegalArgumentException notLegal){}
            }
        }
        assertTrue("no reachable fixture",lead>=0);
        t.path.add(lead);t.load();
        assertTrue(t.forcedHumanMove());
        tick(1000);assertEquals(1,t.path.size());
        t.paused=false;t.schedule();
        waitUntil(t,()->t.path.size()>1);
        assertEquals(forced,t.path.get(1).intValue());
        assertEquals(0,t.decisionNumber);
        assertEquals(forced,logged(t,"automatic-forced").getInt("recommendation"));
    }

    @Test public void legacyPoolAndEarlierPreferenceValuesRestore()throws Exception{
        reset();TableActivity t=open(true,false);
        pickup(t);
        JSONObject old=t.snapshot();
        old.put("version",1);old.remove("paused");
        old.remove("opponentPolicyVersion");old.remove("modernBotPolicy");old.remove("adviceLog");old.remove("initialMountain");
        close();
        prefs(TableActivity.SESSION).edit().putString("state",old.toString()).commit();
        prefs("table").edit().putInt(TableActivity.AUTO_ADVICE_MODE,1).putBoolean("auto_equivalent",true).commit();
        TableActivity restored=open(true,false);
        assertTrue(restored.sessionReady);assertFalse(restored.modernBotPolicy);
        assertEquals(1,restored.phase());assertEquals(old.getLong("selected"),restored.selected);
        assertEquals(1,restored.autoAdviceMode);assertTrue(restored.autoEquivalent);
        assertEquals(old.getJSONArray("auction").toString(),new JSONArray(restored.auction).toString());
    }

    @Test public void pausedAutoRestoreIsQuiescentUntilIntentionalResume()throws Exception{
        reset();
        TableActivity original=open(true,false);
        pickup(original);
        original.load();
        original.setAuto(true);
        assertTrue(original.auto);
        original.setAuto(false);
        assertTrue(original.paused);
        assertTrue(original.usedAuto);
        String committed=prefs(TableActivity.SESSION).getString("state","");
        close();
        TableActivity restored=open(true,false);
        assertTrue(restored.paused);
        assertTrue(restored.awaitingResume);
        assertFalse(restored.auto);
        assertFalse(restored.busy);
        assertTrue(restored.usedAuto);
        tick(3000);
        assertEquals(committed,prefs(TableActivity.SESSION).getString("state",""));
        assertEquals(original.samples,restored.samples);
        assertEquals(original.seed,restored.seed);
        assertEquals(original.analysis,restored.analysis);
        android.widget.Button resume=restored.actionCache.get("resume_preparation");
        assertNotNull(resume);
        assertTrue(resume.performClick());
        assertFalse(restored.awaitingResume);
        assertFalse(restored.paused);
        assertFalse(restored.auto);
        assertTrue(restored.usedAuto);
    }

    @Test public void corruptSessionPreservedWithoutFreshGame()throws Exception{
        reset();
        TableActivity initial=open(true,false);
        pickup(initial);
        String valid=initial.snapshot().toString();
        close();
        JSONObject wrong=new JSONObject(valid);
        wrong.put("paused",1);
        JSONObject missingPolicy=new JSONObject(valid);
        missingPolicy.remove("modernBotPolicy");
        String[] cases={"{\"version\":2",wrong.toString(),missingPolicy.toString(),
            valid.replaceFirst("\"version\":","\"version\":2,\"version\":")};
        for(String bad:cases){
            assertTrue(prefs(TableActivity.SESSION).edit().putString("state",bad).commit());
            TableActivity rejected=open(true,false);
            assertFalse(rejected.sessionReady);
            assertNull(rejected.model);
            tick(1000);
            assertEquals(bad,prefs(TableActivity.SESSION).getString("state",""));
            close();
        }
    }

}
