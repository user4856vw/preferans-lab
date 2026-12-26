package org.preferanslab;

import android.app.AlertDialog;
import android.view.View;
import android.view.ViewGroup;
import android.widget.CheckBox;
import android.widget.SeekBar;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.shadows.ShadowAlertDialog;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class AutoAcknowledgementVerification extends LocalTableVerification {
    CheckBox checkbox(View view,String text){
        if(view instanceof CheckBox && text.contentEquals(((CheckBox)view).getText()))return (CheckBox)view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){
                CheckBox found=checkbox(group.getChildAt(i),text);
                if(found!=null)return found;
            }
        }
        return null;
    }
    AlertDialog warning(TableActivity t){
        t.toggleAuto();
        AlertDialog dialog=ShadowAlertDialog.getLatestAlertDialog();
        assertNotNull(dialog);assertTrue(dialog.isShowing());assertFalse(t.auto);
        return dialog;
    }
    CheckBox acknowledgement(AlertDialog dialog){
        CheckBox box=checkbox(dialog.getWindow().getDecorView(),"Прочитано, понятно. Больше не показывать.");
        assertNotNull(box);return box;
    }
    @Test public void acknowledgementCancelRepeatPersistAndReset(){
        reset();TableActivity t=open(true,false);pickup(t);
        AlertDialog dialog=warning(t);
        assertFalse(acknowledgement(dialog).isChecked());
        acknowledgement(dialog).setChecked(true);
        dialog.getButton(-2).performClick();
        assertFalse(t.auto);assertFalse(prefs("table").getBoolean(TableActivity.AUTO_ACK,false));
        dialog=warning(t);dialog.getButton(-1).performClick();
        assertTrue(t.auto);assertTrue(t.usedAuto);
        assertFalse(prefs("table").getBoolean(TableActivity.AUTO_ACK,false));
        t.setAuto(false);
        dialog=warning(t);acknowledgement(dialog).setChecked(true);
        dialog.getButton(-1).performClick();
        assertTrue(t.auto);assertTrue(prefs("table").getBoolean(TableActivity.AUTO_ACK,false));
        t.setAuto(false);close();
        t=open(true,false);pickup(t);t.toggleAuto();
        assertTrue(t.auto);t.setAuto(false);
        t.settings();
        CheckBox show=checkbox(t.settingsDialog.getWindow().getDecorView(),"Показывать предупреждение перед режимом «Авто»");
        assertNotNull(show);assertFalse(show.isChecked());show.setChecked(true);
        t.settingsDialog.getButton(-1).performClick();
        tick(0);
        assertFalse(prefs("table").getBoolean(TableActivity.AUTO_ACK,false));
        warning(t).getButton(-2).performClick();
    }

    @Test public void singleStepCommitsDiscardAndWaitsForExplicitAction() throws Exception {
        reset();TableActivity t=open(true,false);pickup(t);
        prefs("table").edit().putBoolean(TableActivity.AUTO_ACK,true).commit();
        t.actionCache.get("auto_step").performClick();
        waitUntil(t,()->t.phase()==3);
        assertTrue(t.paused);assertFalse(t.auto);assertEquals(-1,t.declared);
        long discard=t.discard;
        tick(20000);
        assertEquals(3,t.phase());assertEquals(discard,t.discard);assertEquals(-1,t.declared);
        assertTrue(new JSONObject(prefs(TableActivity.SESSION).getString("state","")).getBoolean("paused"));
        t.actionCache.get("auto_step").performClick();
        waitUntil(t,()->t.declared>=0);
        assertTrue(t.paused);assertFalse(t.auto);assertTrue(t.defence.isEmpty());assertTrue(t.path.isEmpty());
    }

    private SeekBar seekbar(View view) {
        if(view instanceof SeekBar)return (SeekBar)view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){
                SeekBar found=seekbar(group.getChildAt(i));
                if(found!=null)return found;
            }
        }
        return null;
    }

    @Test public void changingAutoTimingReplacesThePendingDelay() throws Exception {
        reset();TableActivity t=open(true,false);pickup(t);
        t.setAuto(true);
        t.settings();
        long decisions=t.decisionNumber;
        tick(1500);
        assertEquals(decisions,t.decisionNumber);
        View settings=t.settingsDialog.getWindow().getDecorView();
        checkbox(settings,"Задать интервал авто").setChecked(true);
        SeekBar delay=seekbar(settings);assertNotNull(delay);delay.setProgress(delay.getMax());
        t.settingsDialog.getButton(-1).performClick();tick(0);
        assertEquals(10000,t.autoStepDelay());assertEquals(10000,t.autoTrickDelay());
        // A simulated traversal can advance the UI clock a few milliseconds.
        // A nine-second window still detects the superseded 550 ms callback.
        tick(9000);
        assertEquals(decisions,t.decisionNumber);assertEquals(1,t.phase());
        t.settings();
        seekbar(t.settingsDialog.getWindow().getDecorView()).setProgress(0);
        t.settingsDialog.getButton(-1).performClick();tick(0);
        assertEquals(500,t.autoStepDelay());assertEquals(500,prefs("table").getInt("auto_delay_ms",0));
        tick(350);assertEquals(decisions,t.decisionNumber);
        tick(300);assertEquals(decisions+1,t.decisionNumber);
        t.setAuto(false);tick(30000);
        assertEquals(1,t.phase());assertFalse(t.busy);assertFalse(t.auto);
    }

    @Test public void transitionalDevelopmentPauseBitIsPreserved() throws Exception {
        reset();TableActivity t=open(true,false);pickup(t);t.paused=true;t.saveSession();close();
        JSONObject legacy=new JSONObject(prefs(TableActivity.SESSION).getString("state","")).put("version",1);
        legacy.remove("opponentPolicyVersion");assertFalse(legacy.getBoolean("autoUsed"));
        prefs(TableActivity.SESSION).edit().putString("state",legacy.toString()).commit();
        t=open(true,false);
        assertTrue(t.sessionReady);assertTrue(t.paused);assertTrue(t.awaitingResume);assertFalse(t.auto);
        assertEquals(SessionSnapshot.VERSION,t.snapshot().getInt("version"));
    }
}
