package org.preferanslab;
import android.content.*;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.uiautomator.*;
import org.junit.Test;
import org.junit.runner.RunWith;
import static org.junit.Assert.*;
import java.util.*;
import java.util.regex.Pattern;
@RunWith(AndroidJUnit4.class)
public class TableSmokeTest {
    private final UiDevice device=UiDevice.getInstance(InstrumentationRegistry.getInstrumentation());
    private UiObject2 text(String s){UiObject2 v=device.wait(Until.findObject(By.text(s)),3000);if(v==null){try{new UiScrollable(new UiSelector().scrollable(true)).scrollIntoView(new UiSelector().text(s));}catch(UiObjectNotFoundException ignored){}v=device.wait(Until.findObject(By.text(s)),12000);}assertNotNull("Missing text: "+s,v);return v;}
    @Test public void actualDealFromTalonThroughSettlement() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);c.startActivity(launch);
        text("Игровой стол").click();
        text("Выбрать контракт").click();
        // All 25 ordinary contracts have explicit suit/level controls.
        android.graphics.Rect reference=text("6 ♠").getVisibleBounds();
        for(String suit:new String[]{"♠","♣","♦","♥","БК"}){
            android.graphics.Rect r=text("6 "+suit).getVisibleBounds();
            assertEquals(reference.width(),r.width());assertEquals(reference.height(),r.height());
        }
        // Scroll if the landscape dialog cannot display the entire grid.
        try{new UiScrollable(new UiSelector().scrollable(true)).scrollIntoView(new UiSelector().text("Мизер"));}catch(UiObjectNotFoundException ignored){}
        android.graphics.Rect mr=text("Мизер").getVisibleBounds();
        assertEquals(reference.width(),mr.width());assertEquals(reference.height(),mr.height());
        try{new UiScrollable(new UiSelector().scrollable(true)).scrollToBeginning(10);}catch(UiObjectNotFoundException ignored){}
        text("7 ♦").click();
        text("Подтвердить снос");
        assertTrue(device.hasObject(By.textStartsWith("7 ♦")));
        device.pressBack();
        text("Игровой стол").click();
        text("Выбрать контракт").click();
        text("Мизер").click();
        text("Подтвердить снос");
        Pattern p=Pattern.compile("(Т|К|Д|В|10|9|8|7)[♠♥♦♣]");
        List<UiObject2> cards=device.findObjects(By.desc(p));assertTrue("Expected selectable cards",cards.size()>=2);
        String first=cards.get(0).getContentDescription(),second=cards.get(1).getContentDescription();
        device.findObject(By.desc(first)).click();device.waitForIdle();
        device.findObject(By.desc(second)).click();device.waitForIdle();
        text("Подтвердить снос").click();
        text("Авто").click();
        assertTrue("Round must finish",device.wait(Until.hasObject(By.text("Следующая раздача")),180000));
        assertTrue(device.hasObject(By.textStartsWith("Контракт сыгран"))||device.hasObject(By.textStartsWith("Контракт не сыгран")));
        text("История ходов").click();text("Закрыть").click();
    }
}
