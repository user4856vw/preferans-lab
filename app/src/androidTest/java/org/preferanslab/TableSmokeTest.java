package org.preferanslab;
import android.content.*;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.uiautomator.*;
import org.junit.Test;
import org.junit.runner.RunWith;
import static org.junit.Assert.*;
import java.util.*;
import java.io.File;
import java.util.regex.Pattern;
import org.json.*;
@RunWith(AndroidJUnit4.class)
public class TableSmokeTest {
    private final UiDevice device=UiDevice.getInstance(InstrumentationRegistry.getInstrumentation());
    private static final String PKG="org.preferanslab";
    private UiObject2 text(String s){
        UiObject2 v=device.wait(Until.findObject(By.pkg(PKG).text(s)),15000);
        assertNotNull("Missing text: "+s,v);return v;
    }
    private UiObject2 contractCell(String s) throws UiObjectNotFoundException {
        UiObject2 container=device.wait(Until.findObject(By.res(PKG,"contract_scroll")),15000);
        assertNotNull("Contract grid missing",container);
        UiObject2 v=container.findObject(By.text(s));
        if(v==null){
            UiScrollable grid=new UiScrollable(new UiSelector().resourceId(PKG+":id/contract_scroll"));
            assertTrue("Contract absent from grid: "+s,grid.scrollIntoView(new UiSelector().text(s)));
            container=device.wait(Until.findObject(By.res(PKG,"contract_scroll")),15000);
            assertNotNull("Contract grid disappeared",container);
            v=container.findObject(By.text(s));
        }
        assertNotNull("Contract cell missing: "+s,v);
        assertTrue("Contract not enabled: "+s,v.isEnabled());
        return v;
    }
    private void capture(Context c,String name) throws Exception {
        File dir=new File(c.getFilesDir(),"ui-proof");assertTrue(dir.isDirectory()||dir.mkdirs());
        device.waitForIdle();
        File png=new File(dir,name+".png"),xml=new File(dir,name+".xml");
        assertTrue("Could not save screenshot "+name,device.takeScreenshot(png));
        device.dumpWindowHierarchy(xml);
        // Gradle may uninstall the target APK before the host retrieves
        // artifacts. Copy evidence while it is still installed, as shell.
        for(File f:new File[]{png,xml}){
            String cmd="mkdir -p /data/local/tmp/preferans-ui-proof && run-as "+PKG+" cat files/ui-proof/"+f.getName()+" > /data/local/tmp/preferans-ui-proof/"+f.getName();
            android.os.ParcelFileDescriptor fd=InstrumentationRegistry.getInstrumentation().getUiAutomation().executeShellCommand(cmd);
            try(java.io.InputStream in=new android.os.ParcelFileDescriptor.AutoCloseInputStream(fd)){while(in.read()!=-1){}}
        }
    }
    private void proof(Context c,String name){try{capture(c,name);}catch(Exception e){throw new AssertionError("Evidence capture failed: "+name,e);}}
    @org.junit.Rule public org.junit.rules.TestWatcher evidence=new org.junit.rules.TestWatcher(){
        @Override protected void failed(Throwable e,org.junit.runner.Description d){
            try{capture(InstrumentationRegistry.getInstrumentation().getTargetContext(),"failure-"+d.getMethodName());}
            catch(Throwable ex){android.util.Log.e("PreferansLab","Failure evidence unavailable",ex);}
        }
    };
    @Test public void profilesInformationBoundary() throws Exception {
        int[] empty={},heap={0,0,0};
        JSONObject r=new JSONObject(TableActivity.profileState(123,456,0,new int[]{-1,-1,-1},0,-1,empty,empty,8,true,0,1,0,heap));
        assertEquals(0,r.getLong("talon"));assertEquals(-1,r.getInt("talonCard"));assertTrue(r.getBoolean("raspas"));
        JSONObject l=new JSONObject(TableActivity.profileState(123,456,0,empty,0,-1,empty,empty,8,true,0,2,1,heap));
        assertEquals(5,l.getJSONArray("allowed").getInt(1));
    }
    @Test public void competitiveInformationBoundary() throws Exception {
        assertTrue(LabApplication.awaitEndgames(60));
        int[] empty={};long seed=20261201,analysis=123;
        JSONObject a=new JSONObject(TableActivity.competitiveState(seed,analysis,0,empty,0,-1,empty,empty,8,true,0));
        assertEquals(0,a.getInt("phase"));assertEquals(0,a.getLong("talon"));assertFalse(a.has("hands"));assertEquals(10,Long.bitCount(a.getLong("own")));
        JSONObject b=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{0,-1,-1},0,-1,empty,empty,8,true,0));
        assertEquals(1,b.getInt("phase"));assertEquals(12,Long.bitCount(b.getLong("own")));
        long h=b.getLong("own"),dead=Long.lowestOneBit(h);dead|=Long.lowestOneBit(h&~dead);
        JSONObject c=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{0,-1,-1},dead,-1,empty,empty,8,true,0));
        assertEquals(3,c.getInt("phase"));assertEquals(10,Long.bitCount(c.getLong("own")));
        JSONObject f=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{0,-1,-1},dead,0,new int[]{0,0},empty,8,true,0));
        assertTrue(f.getBoolean("done"));assertTrue(f.getBoolean("unplayed"));assertEquals(2,f.getJSONObject("settlement").getJSONArray("pool").getInt(0));
        JSONObject opponent=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{-1,15,-1},0,-1,empty,empty,8,true,0));
        assertEquals(1,opponent.getInt("declarer"));assertTrue(opponent.getJSONArray("hands").isNull(1));assertFalse(opponent.getJSONArray("hands").isNull(2));
        JSONObject raspas=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{-1,-1,-1},0,-1,empty,empty,8,true,0));
        assertTrue(raspas.getBoolean("raspas"));assertEquals(1,Long.bitCount(raspas.getLong("talon")));assertTrue(raspas.getJSONArray("hands").isNull(1));
    }
    @Test public void competitiveAuctionAndSettlement() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);c.startActivity(launch);
        text("Игровой стол").click();text("Сочи").click();
        text("Сделать заявку").click();proof(c,"05-competitive-auction");
        contractCell("6 ♠").click();
        // Keep passing if the bots contest the auction. The human can
        // therefore end up either defending, declaring or playing raspas.
        long until=android.os.SystemClock.elapsedRealtime()+30000;
        while(android.os.SystemClock.elapsedRealtime()<until){
            UiObject2 discard=device.findObject(By.text("Подтвердить снос"));
            if(discard!=null){
                Pattern p=Pattern.compile("(Т|К|Д|В|10|9|8|7)[♠♥♦♣]");
                List<UiObject2> cards=device.findObjects(By.desc(p));assertTrue(cards.size()>=2);
                String a=cards.get(0).getContentDescription(),b=cards.get(1).getContentDescription();
                device.findObject(By.desc(a)).click();device.waitForIdle();
                device.findObject(By.desc(b)).click();device.waitForIdle();text("Подтвердить снос").click();continue;
            }
            UiObject2 declare=device.findObject(By.text("Заказать контракт"));
            if(declare!=null){declare.click();contractCell("6 ♠").click();continue;}
            UiObject2 pass=device.findObject(By.text("Пас"));if(pass!=null){pass.click();continue;}
            UiObject2 whist=device.findObject(By.text("Вист"));if(whist!=null){whist.click();continue;}
            UiObject2 auto=device.findObject(By.text("Авто"));if(auto!=null){proof(c,"06-competitive-table");auto.click();break;}
            if(device.hasObject(By.text("Следующая раздача")))break;
            Thread.sleep(150);
        }
        boolean settled=device.wait(Until.hasObject(By.text("Следующая раздача")),180000);
        if(!settled)proof(c,"failure-competitive");
        assertTrue("Competitive round must settle",settled);
        proof(c,"07-competitive-settlement");text("Пуля · гора · висты").click();proof(c,"08-score-sheet");text("Закрыть").click();
        JSONObject before=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
        assertTrue(before.getBoolean("recorded"));assertEquals(1,before.getJSONArray("rounds").length());
        device.pressBack();text("Игровой стол").click();text("Сочи").click();text("Следующая раздача");
        JSONObject after=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
        for(String k:new String[]{"seed","path","pool","mountain","whists","rounds","recorded"})assertEquals(before.get(k).toString(),after.get(k).toString());
        proof(c,"09-restored-settlement");
    }
    @Test public void actualDealFromTalonThroughSettlement() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);c.startActivity(launch);
        text("Учебный стол");assertTrue("Both packaged tablebases must load",LabApplication.awaitEndgames(60));
        text("Учебный стол").click();
        text("Выбрать контракт").click();
        proof(c,"01-contract-grid");
        // All 25 ordinary contracts have explicit suit/level controls.
        android.graphics.Rect reference=contractCell("6 ♠").getVisibleBounds();
        for(String suit:new String[]{"♠","♣","♦","♥","БК"}){
            android.graphics.Rect r=contractCell("6 "+suit).getVisibleBounds();
            assertEquals(reference.width(),r.width());assertEquals(reference.height(),r.height());
        }
        // Scroll if the landscape dialog cannot display the entire grid.
        android.graphics.Rect mr=contractCell("Мизер").getVisibleBounds();
        assertEquals(reference.width(),mr.width());assertEquals(reference.height(),mr.height());
        contractCell("7 ♦").click();
        assertTrue("Contract dialog did not close",device.wait(Until.gone(By.res(PKG,"contract_scroll")),10000));
        text("Подтвердить снос");
        assertTrue(device.hasObject(By.textStartsWith("7 ♦")));proof(c,"02-diamond-contract");
        device.pressBack();
        text("Учебный стол").click();
        text("Выбрать контракт").click();
        contractCell("Мизер").click();
        assertTrue("Misere dialog did not close",device.wait(Until.gone(By.res(PKG,"contract_scroll")),10000));
        text("Подтвердить снос");
        Pattern p=Pattern.compile("(Т|К|Д|В|10|9|8|7)[♠♥♦♣]");
        List<UiObject2> cards=device.findObjects(By.desc(p));assertTrue("Expected selectable cards",cards.size()>=2);
        String first=cards.get(0).getContentDescription(),second=cards.get(1).getContentDescription();
        device.findObject(By.desc(first)).click();device.waitForIdle();
        device.findObject(By.desc(second)).click();device.waitForIdle();
        text("Подтвердить снос").click();
        proof(c,"03-table");text("Авто").click();
        assertTrue("Round must finish",device.wait(Until.hasObject(By.text("Следующая раздача")),180000));
        assertTrue(device.hasObject(By.textStartsWith("Контракт сыгран"))||device.hasObject(By.textStartsWith("Контракт не сыгран")));
        proof(c,"04-settlement");text("История ходов").click();text("Закрыть").click();
    }
}
