package org.preferanslab;

import static org.junit.Assert.*;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.Spinner;
import android.widget.ToggleButton;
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
import org.robolectric.annotation.GraphicsMode;
import org.robolectric.shadows.ShadowAlertDialog;
import java.util.Arrays;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class DomainInvariantVerification {
    private static Context app(){return RuntimeEnvironment.getApplication();}
    private static SharedPreferences prefs(String name){return app().getSharedPreferences(name,0);}
    @Before public void initialize(){
        LabApplication.resources=new DeviceResources(app());
        for(String store:new String[]{CompetitiveSessionStore.name(0),CompetitiveSessionStore.name(1),
                CompetitiveSessionStore.name(2),LabStats.ROUNDS,LabStats.TRAINING,"table","words",DealArchive.STORE})
            assertTrue(prefs(store).edit().clear().commit());
        assertTrue(prefs("table").edit().putBoolean("auto_forced",false).putBoolean("pin_analysis",false).commit());
    }
    private static ActivityController<TableActivity> table(){
        return Robolectric.buildActivity(TableActivity.class,new Intent(app(),TableActivity.class)
            .putExtra("competitive",true).putExtra("profile",2)).setup();
    }
    private static String raw(){return prefs(CompetitiveSessionStore.name(2)).getString(CompetitiveSessionStore.STATE,null);}
    private static void stats(int expected,int mountain) throws Exception {
        JSONObject s=StatisticsSnapshot.read(app());
        assertEquals(0,s.getInt("unreadableIndexRows"));assertEquals(0,s.getInt("unreadableLedgers"));
        assertEquals(0,s.getInt("indexConflicts"));
        JSONArray groups=s.getJSONArray("competitive");int count=0,total=0;
        for(int i=0;i<groups.length();i++){
            JSONObject row=groups.getJSONObject(i);
            assertEquals(2,row.getInt("profile"));count+=row.getInt("settled");total+=row.getInt("mountain");
        }
        assertEquals(expected,count);assertEquals(mountain,total);
    }
    private static void rejectSnapshot(JSONObject snapshot) throws Exception {
        try{SessionSnapshot.read(snapshot.toString(),2);fail("invalid score accepted");}catch(JSONException expected){}
    }

    @Test public void actualSignedPassoutRestoresIndexesArchivesAndRetires() throws Exception {
        try(ActivityController<TableActivity> controller=table()){
            TableActivity t=controller.get();
            for(int i=0;i<LeningradReplayFixture.DEALS.length;i++){
                int[] row=LeningradReplayFixture.DEALS[i];
                if(i>0)t.fresh(true);
                t.paused=true;t.awaitingResume=false;t.seed=row[0];t.analysis=123;t.leader=row[1];t.streak=row[2];
                assertArrayEquals(Arrays.copyOfRange(row,3,6),t.initialMountain);
                t.auction.clear();t.auction.addAll(Arrays.asList(-1,-1,-1));
                t.path.clear();for(int n=6;n<row.length;n++)t.path.add(row[n]);
                t.load();assertTrue(t.done()&&t.finishedRecorded);
                assertEquals(i+1,SessionSnapshot.read(raw(),2).getJSONArray("rounds").length());
            }
            assertArrayEquals(new int[]{242,296,290},t.mountain);
            assertTrue(t.detail.getText().toString().contains("-6"));assertFalse(t.detail.getText().toString().contains("+-6"));
            stats(15,242);
            JSONObject snapshot=SessionSnapshot.read(raw(),2);
            JSONObject last=snapshot.getJSONArray("rounds").getJSONObject(14);
            assertEquals("[-6,60,-6]",last.getJSONObject("settlement").getJSONArray("mountain").toString());
            assertTrue(SessionSnapshot.sameSettlement(last.getJSONObject("settlement"),t.model.getJSONObject("settlement"),2));
            JSONObject bad=new JSONObject(snapshot.toString());
            bad.getJSONArray("mountain").put(0,-1);rejectSnapshot(bad);
            bad=new JSONObject(snapshot.toString());
            bad.getJSONArray("rounds").getJSONObject(14).getJSONObject("settlement").getJSONArray("mountain").put(0,-7);rejectSnapshot(bad);
            bad=new JSONObject(snapshot.toString());
            bad.getJSONArray("rounds").getJSONObject(14).put("bid",0);rejectSnapshot(bad);
            String archive=new DealArchive(app()).save(t.completedArchiveEntry());
            assertNotNull(DealArchive.Replay.fromEntry(new DealArchive(app()).read(archive)));
            controller.recreate();t=controller.get();
            assertTrue(t.sessionReady&&t.done());assertArrayEquals(new int[]{242,296,290},t.mountain);
            assertTrue(prefs(LabStats.ROUNDS).edit().clear().commit());stats(15,242);
        }
        // Recreate from the stored record, not from an existing activity.
        try(ActivityController<TableActivity> restored=table()){
            TableActivity t=restored.get();
            assertTrue(t.sessionReady&&t.done());assertEquals(15,t.rounds.length());
            assertArrayEquals(new int[]{242,296,290},t.mountain);
            assertTrue(LabStats.recordRounds(app(),t.rounds));assertTrue(LabStats.recordRounds(app(),t.rounds));stats(15,242);
            t.fresh(true);
            assertArrayEquals(new int[]{242,296,290},t.initialMountain);
            assertEquals(15,SessionSnapshot.read(raw(),2).getJSONArray("rounds").length());
            t.endPool();assertTrue(t.isFinishing());assertNull(raw());stats(15,242);
        }
        assertEquals(1,new DealArchive(app()).list().size());
    }

    private static View find(View view,String description){
        if(description.contentEquals(view.getContentDescription()==null?"":view.getContentDescription()))return view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){View result=find(group.getChildAt(i),description);if(result!=null)return result;}
        }
        return null;
    }
    private static Button button(View view,String label){
        if(view instanceof Button&&label.contentEquals(((Button)view).getText()))return (Button)view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){Button result=button(group.getChildAt(i),label);if(result!=null)return result;}
        }
        return null;
    }
    private static void layout(View root){
        root.requestLayout();root.measure(View.MeasureSpec.makeMeasureSpec(500,View.MeasureSpec.EXACTLY),
            View.MeasureSpec.makeMeasureSpec(900,View.MeasureSpec.EXACTLY));root.layout(0,0,500,900);
        Shadows.shadowOf(Looper.getMainLooper()).idle();
    }
    @Test public void actualEditorSelectorAndFieldsRejectCapacityPhaseAndHistoryContradictions(){
        try(ActivityController<TrainingSetupActivity> controller=Robolectric.buildActivity(TrainingSetupActivity.class).setup()){
            View root=controller.get().getWindow().getDecorView();
            ((Spinner)find(root,"Источник")).setSelection(1);layout(root);
            EditText hand=(EditText)find(root,"Осталось у игрока 1");
            EditText table=(EditText)find(root,"На столе по порядку");
            EditText talon=(EditText)find(root,"Прикуп до торговли или распасов · по порядку");
            EditText discard=(EditText)find(root,"Две карты сноса");
            EditText played=(EditText)find(root,"Разыграно в завершённых взятках");
            EditText history=(EditText)find(root,"История завершённых взяток · по порядку");
            Button launch=button(root,"Открыть стол");
            hand.setText("SA SK SQ SJ ST S9 S8 S7 HA HK HQ");
            assertNotNull(hand.getError());assertFalse(launch.isEnabled());
            hand.setText("SA SK SQ SJ ST S9 S8 S7 HA HK");assertNull(hand.getError());
            button(root,"Выбрать карты · Осталось у игрока 1").performClick();
            AlertDialog dialog=ShadowAlertDialog.getLatestAlertDialog();
            View dr=dialog.getWindow().getDecorView();
            ToggleButton free=(ToggleButton)find(dr,"Q♥"),selected=(ToggleButton)find(dr,"A♠");
            assertFalse(free.isEnabled());assertTrue(selected.isChecked()&&selected.isEnabled());
            selected.performClick();assertTrue(free.isEnabled());free.performClick();assertFalse(selected.isEnabled());
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick());
            // AlertDialog dispatches its positive listener and dismissal via the main looper.
            // Do not edit the underlying activity before the selected cards actually commit.
            Shadows.shadowOf(Looper.getMainLooper()).idle();
            assertFalse(dialog.isShowing());
            assertEquals("SK SQ SJ ST S9 S8 S7 HA HK HQ",hand.getText().toString());
            assertEquals(10,TrainingCardEditor.cards(hand.getText().toString()).length);
            assertNull(hand.getError());
            hand.setText("");assertEquals("",hand.getText().toString());assertNull(hand.getError());
            table.setText("SA SK SQ");assertNotNull(table.getError());assertFalse(launch.isEnabled());table.setText("");
            discard.setText("SA SK SQ");assertNotNull(discard.getError());discard.setText("SA SK");
            talon.setText("HA HK");assertNotNull(talon.getError());assertFalse(launch.isEnabled());
            ((Spinner)find(root,"Контракт")).setSelection(6);layout(root);
            assertEquals("",hand.getText().toString());assertNull(hand.getError());
            assertEquals("HA HK",talon.getText().toString());
            assertNotNull(discard.getError());assertNull(talon.getError());assertEquals("SA SK",discard.getText().toString());
            discard.setText("");talon.setText("HA HK HQ");assertNotNull(talon.getError());talon.setText("HA HK");
            ((Spinner)find(root,"Начало")).setSelection(1);layout(root);
            played.setText("SA");assertNotNull(played.getError());assertFalse(launch.isEnabled());played.setText("");
            ((Spinner)find(root,"Начало")).setSelection(0);((Spinner)find(root,"Контракт")).setSelection(4);layout(root);
            talon.setText("");history.setText("SA");hand.setText("SA");
            assertNotNull(history.getError());assertNotNull(hand.getError());assertFalse(launch.isEnabled());
            hand.setText("");played.setText("SA");assertNull(history.getError());assertNull(played.getError());
            controller.recreate();root=controller.get().getWindow().getDecorView();layout(root);
            assertEquals("SA",((EditText)find(root,"История завершённых взяток · по порядку")).getText().toString());
        }
    }
}
