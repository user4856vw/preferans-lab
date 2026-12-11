package org.preferanslab;

import android.app.AlertDialog;
import android.view.View;
import android.view.ViewGroup;
import android.widget.CheckBox;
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
        assertFalse(prefs("table").getBoolean(TableActivity.AUTO_ACK,false));
        warning(t).getButton(-2).performClick();
    }
}
