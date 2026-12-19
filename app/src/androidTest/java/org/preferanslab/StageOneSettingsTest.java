package org.preferanslab;

import android.app.Activity;
import android.app.Instrumentation;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Rect;
import android.view.View;
import android.widget.CheckBox;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.uiautomator.By;
import androidx.test.uiautomator.UiDevice;
import androidx.test.uiautomator.UiObject2;
import androidx.test.uiautomator.Until;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.util.Map;

import static org.junit.Assert.*;

/** Execute only against a disposable device fixture. */
@RunWith(AndroidJUnit4.class)
public class StageOneSettingsTest {
    private final Instrumentation instrumentation = InstrumentationRegistry.getInstrumentation();
    private final Context target = instrumentation.getTargetContext();
    private final UiDevice device = UiDevice.getInstance(instrumentation);

    private <T extends Activity> T open(Class<T> type) {
        Intent intent = new Intent(target, type).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        return type.cast(instrumentation.startActivitySync(intent));
    }

    private UiObject2 object(androidx.test.uiautomator.BySelector selector) {
        UiObject2 found = device.wait(Until.findObject(selector), 10000);
        assertNotNull("Missing application control " + selector, found);
        return found;
    }

    private void save() { object(By.res("android", "button1")).click(); }
    private void cancel() { object(By.res("android", "button2")).click(); }

    private void openHomeSettings() {
        DeviceChecks.reveal("Настройки", () -> DeviceChecks.homeButton("Настройки"));
        DeviceChecks.tappable(device, By.pkg(target.getPackageName()).text("Настройки")).click();
    }

    private void editor() {
        object(By.res(target.getPackageName(), "settings_scroll"));
        Rect bounds = object(By.res("android", "button1")).getVisibleBounds();
        assertTrue("Save must remain reachable", bounds.width() > 0 && bounds.height() > 0);
    }

    private void screenshot(String name) {
        File directory = new File(target.getExternalFilesDir(null), "wp1-proof");
        assertTrue(directory.isDirectory() || directory.mkdirs());
        assertTrue(device.takeScreenshot(new File(directory, name + ".png")));
    }

    @Test public void sharedSettingsOnBothTablesAndOrientations() throws Exception {
        SharedPreferences session = target.getSharedPreferences(TableActivity.SESSION, 0);
        SharedPreferences settings = TableSettings.preferences(target);
        assertTrue("use a disposable application fixture", session.edit().clear().commit());
        settings.edit().remove("four").commit();
        try {
            device.setOrientationNatural();
            open(HomeActivity.class);
            openHomeSettings();
            editor();
            screenshot("home-settings-portrait");
            object(By.res(target.getPackageName(), "settings_four")).click();
            save();
            instrumentation.waitForIdleSync();
            assertFalse(session.contains("state"));
            assertFalse(settings.getBoolean("four", true));
            for (boolean competitive : new boolean[]{true, false}) {
                Intent intent = new Intent(target, TableActivity.class).putExtra("competitive", competitive)
                        .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
                TableActivity table = (TableActivity) instrumentation.startActivitySync(intent);
                instrumentation.runOnMainSync(() -> {
                    table.paused = true;
                    table.saveSession();
                    assertEquals(competitive, table.competitive);
                });
                String before = session.getString("state", null);
                object(By.desc("Настройки")).click();
                editor();
                DeviceChecks.orientation(device, table, true);
                device.setOrientationLeft();
                DeviceChecks.orientation(device, table, false);
                editor();
                instrumentation.runOnMainSync(() -> {
                    assertNotNull(table.settingsDialog);
                    CheckBox four = table.settingsDialog.findViewById(R.id.settings_four);
                    assertFalse(four.isChecked());
                    assertEquals(View.VISIBLE, four.getVisibility());
                });
                screenshot(competitive ? "game-settings-landscape" : "training-settings-landscape");
                cancel();
                assertEquals(before, session.getString("state", null));
                device.setOrientationNatural();
            }
        } finally { device.unfreezeRotation(); }
    }

    @Test public void cancelDoesNotTouchPreferencesOrCheckpoint() {
        TableActivity game = open(TableActivity.class);
        instrumentation.runOnMainSync(() -> {
            game.paused = true;
            game.saveSession();
        });
        SharedPreferences preferences = TableSettings.preferences(target);
        SharedPreferences session = target.getSharedPreferences(TableActivity.SESSION, 0);
        Map<String, ?> before = preferences.getAll();
        String current = session.getString("state", null);
        object(By.desc("Настройки")).click();
        editor();
        object(By.res(target.getPackageName(), "settings_four")).click();
        cancel();
        assertEquals(before, preferences.getAll());
        assertEquals(current, session.getString("state", null));
        open(HomeActivity.class);
        openHomeSettings();
        editor();
        object(By.res(target.getPackageName(), "settings_four")).click();
        cancel();
        assertEquals(before, preferences.getAll());
        assertEquals(current, session.getString("state", null));
    }
}
