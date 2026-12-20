package org.preferanslab;

import android.app.Instrumentation;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Rect;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.uiautomator.By;
import androidx.test.uiautomator.UiDevice;
import androidx.test.uiautomator.UiObject2;
import androidx.test.uiautomator.Until;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.util.ArrayList;
import java.util.Map;

import static org.junit.Assert.*;

/** Device checks for the training table using disposable app installations. */
@RunWith(AndroidJUnit4.class)
public class StageTwoTrainingTest {
    private final Instrumentation instrumentation=InstrumentationRegistry.getInstrumentation();
    private final Context target=instrumentation.getTargetContext();
    private final UiDevice device=UiDevice.getInstance(instrumentation);

    private TableActivity open(TrainingScenario position) throws Exception {
        return (TableActivity)instrumentation.startActivitySync(new Intent(target,TableActivity.class)
            .putExtra(TrainingScenario.EXTRA,position.document().toString())
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK));
    }

    private UiObject2 reachable(String label){
        UiObject2 control=device.wait(Until.findObject(By.text(label)),10000);
        assertNotNull(label,control);
        Rect bounds=control.getVisibleBounds();
        assertTrue(label,bounds.width()>0&&bounds.height()>0);
        return control;
    }

    private void screenshot(String name){
        File output=new File(target.getExternalFilesDir(null),"wp2-proof");
        assertTrue(output.isDirectory()||output.mkdirs());
        assertTrue(device.takeScreenshot(new File(output,name+".png")));
    }

    @Test public void visibleControlsAndCursorSurviveRotation() throws Exception {
        try{
            new TableSmokeTest().launchPortraitHome();
            TableActivity table=open(TrainingScenario.random(3,5,0,6,0,0,0,8,true,"391"));
            DeviceChecks.orientation(device, table, true);
            instrumentation.runOnMainSync(()->{
                assertFalse(table.competitive);
                table.tap(Long.numberOfTrailingZeros(table.model.optLong("legal")));
                assertEquals(1,table.path.size());
            });
            reachable("Назад на ход");
            reachable("Позиция и варианты");
            DeviceChecks.orientation(device, table, true);
            screenshot("training-portrait");
            MigrationSessionTest ui=new MigrationSessionTest();
            ArrayList<Integer> before=ui.main(()->new ArrayList<>(table.path));
            device.setOrientationLeft();
            DeviceChecks.orientation(device, table, false);
            assertEquals("Rotation changed the cursor",before,ui.main(()->new ArrayList<>(table.path)));
            DeviceChecks.tappable(device,By.pkg(target.getPackageName()).text("Назад на ход")).click();
            ui.await("Undo did not move to the initial position",10000,()->table.path.isEmpty());
            DeviceChecks.tappable(device,By.pkg(target.getPackageName()).text("Вперёд на ход")).click();
            ui.await("Redo did not restore the same move",10000,()->before.equals(table.path));
            instrumentation.runOnMainSync(()->assertEquals(before,table.path));
            screenshot("training-landscape");
        }finally{
            device.setOrientationNatural();
            device.unfreezeRotation();
        }
    }

    @Test public void closedDraftRestoresPausedWithoutChangingCompetitiveRecords() throws Exception {
        SharedPreferences competition=target.getSharedPreferences(TableActivity.SESSION,0);
        SharedPreferences ledger=target.getSharedPreferences("competitive_rounds_v1",0);
        Map<String,?> state=competition.getAll(), records=ledger.getAll();
        TableActivity original=open(TrainingScenario.random(3,4,0,6,0,0,0,8,false,""));
        instrumentation.runOnMainSync(()->{
            assertTrue(original.model.optJSONArray("hands").isNull(1));
            assertTrue(original.model.optJSONArray("hands").isNull(2));
            original.tap(Long.numberOfTrailingZeros(original.model.optLong("legal")));
            assertEquals(1,original.path.size());
        });
        TrainingScenario recovery=TrainingScenario.read(target,TrainingScenario.DRAFT);
        TableActivity restored=open(recovery);
        instrumentation.waitForIdleSync();
        instrumentation.runOnMainSync(()->{
            assertTrue(restored.paused);
            assertFalse(restored.auto);
            assertArrayEquals(recovery.cursor(),restored.moves());
            assertTrue(restored.model.optJSONArray("hands").isNull(1));
            assertTrue(restored.model.optJSONArray("hands").isNull(2));
        });
        assertEquals(state,competition.getAll());
        assertEquals(records,ledger.getAll());
    }
}
