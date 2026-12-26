package org.preferanslab;
import android.content.*;
import android.app.Activity;
import android.view.View;
import android.widget.Button;
import android.widget.ScrollView;
import android.graphics.Rect;
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry;
import androidx.test.runner.lifecycle.Stage;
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
    // Recover only the independently identified emulator infrastructure
    // obstruction. Never dismiss an ANR belonging to Preferans Lab or any
    // other application, and never retry a gameplay assertion.
    private boolean closePixelLauncherAnr() throws Exception {
        BySelector title=By.pkg("android").text("Pixel Launcher isn't responding");
        if(!device.hasObject(title))return false;
        String name="infra-pixel-launcher-anr-"+android.os.SystemClock.elapsedRealtime();
        capture(InstrumentationRegistry.getInstrumentation().getTargetContext(),name);
        android.util.Log.w("PreferansLab","External launcher ANR obstructed UI; evidence "+name);
        UiObject2 close=device.findObject(By.pkg("android").text("Close app"));
        assertNotNull("Pixel Launcher ANR has no Close app action",close);
        assertTrue("Unexpected launcher ANR action",close.isEnabled());
        close.click();
        assertTrue("External launcher ANR did not close",device.wait(Until.gone(title),10000));
        return true;
    }
    private void launchHome(Intent launch) throws Exception {launchHome(launch,true);}
    private void launchHome(Intent launch,boolean landscape) throws Exception {
        device.wakeUp();
        boolean recovered=closePixelLauncherAnr();
        // Do not request rotation while the launcher owns the foreground.
        // On this emulator it may ignore the request or restore portrait
        // during the subsequent app launch.
        device.executeShellCommand("wm dismiss-keyguard");
        Activity home=InstrumentationRegistry.getInstrumentation().startActivitySync(launch);
        assertTrue("Unexpected launch activity: "+home,home instanceof HomeActivity);
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();
        // Confirm a usable foreground window, not simply a RESUMED
        // Activity. The previous run had RESUMED/DISPLAYED HomeActivity
        // behind a launcher ANR throughout the entire suite.
        long until=android.os.SystemClock.elapsedRealtime()+15000;
        boolean ready=false;
        while(android.os.SystemClock.elapsedRealtime()<until){
            if(device.hasObject(By.pkg("android").text("Pixel Launcher isn't responding"))){
                assertFalse("Repeated external launcher ANR during launch",recovered);
                recovered=closePixelLauncherAnr();
            }
            if(PKG.equals(device.getCurrentPackageName())&&DeviceChecks.homeWindowReady()&&
                device.hasObject(By.pkg(PKG).text("Учебный стол"))&&
                device.hasObject(By.pkg(PKG).text("Игровой стол"))){
                ready=true;break;
            }
            Thread.sleep(100);
        }
        assertTrue("Home not accessible after launch; foreground package="+device.getCurrentPackageName(),ready);
        orientHome(landscape);
    }
    private void orientHome(boolean landscape) throws Exception {
        // Rotation can recreate HomeActivity. Inspect the currently resumed
        // instance and the measured window, not the old Activity reference.
        assertEquals("Home must own foreground before rotation",PKG,device.getCurrentPackageName());
        if(landscape)device.setOrientationLeft();else device.setOrientationNatural();
        final int expected=landscape?android.content.res.Configuration.ORIENTATION_LANDSCAPE:
            android.content.res.Configuration.ORIENTATION_PORTRAIT;
        final int expectedRotation=landscape?android.view.Surface.ROTATION_90:android.view.Surface.ROTATION_0;
        long until=android.os.SystemClock.elapsedRealtime()+15000;
        boolean ready=false;
        String[] geometry={"No resumed home"};
        while(android.os.SystemClock.elapsedRealtime()<until){
            final boolean[] matched={false};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                for(Activity a:ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED)){
                    if(!(a instanceof HomeActivity))continue;
                    View decor=a.getWindow().getDecorView();
                    int w=decor.getWidth(),h=decor.getHeight();
                    int actual=a.getResources().getConfiguration().orientation;
                    geometry[0]="configuration="+actual+" window="+w+"x"+h+" focus="+decor.hasWindowFocus();
                    matched[0]=actual==expected&&decor.hasWindowFocus()&&!decor.isLayoutRequested()&&
                        w>0&&h>0&&(landscape?w>h:h>w);
                }
            });
            if(matched[0]&&device.getDisplayRotation()==expectedRotation&&PKG.equals(device.getCurrentPackageName())&&
                device.hasObject(By.pkg(PKG).text("Учебный стол"))&&device.hasObject(By.pkg(PKG).text("Игровой стол"))){
                ready=true;break;
            }
            Thread.sleep(100);
        }
        assertTrue("Requested home orientation not achieved: landscape="+landscape+
            " displayRotation="+device.getDisplayRotation()+" "+geometry[0],ready);
        android.util.Log.i("PreferansLab","Verified home orientation: "+geometry[0]+" displayRotation="+device.getDisplayRotation());
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
    }
    private UiObject2 text(String s){
        UiObject2 v=device.wait(Until.findObject(By.pkg(PKG).text(s)),15000);
        assertNotNull("Missing text: "+s,v);return v;
    }
    // Android's standard AlertDialog buttons may transform text to uppercase.
    // Identify the actual positive button by its stable resource ID, and still
    // verify its semantic label and successful dismissal.
    private void cancelDialog(){
        BySelector selector=By.res("android","button2").pkg(PKG);
        UiObject2 cancel=device.wait(Until.findObject(selector),15000);
        assertNotNull("Missing negative dialog button",cancel);
        assertTrue("Unexpected negative action: "+cancel.getText(),"Отмена".equalsIgnoreCase(cancel.getText()));
        DeviceChecks.tapFocused(device,"Отмена",()->DeviceChecks.focusedDialogButton(android.R.id.button2,"Отмена"));
        assertTrue(device.wait(Until.gone(selector),10000));device.waitForIdle();
    }
    private void closeDialog() {
        BySelector selector=By.res("android","button1").pkg(PKG);
        UiObject2 close=device.wait(Until.findObject(selector),15000);
        assertNotNull("Missing positive dialog button",close);
        assertTrue("Unexpected dialog action: "+close.getText(),"Закрыть".equalsIgnoreCase(close.getText()));
        assertTrue("Close button disabled",close.isEnabled());
        DeviceChecks.tapFocused(device,"Закрыть",()->DeviceChecks.focusedDialogButton(android.R.id.button1,"Закрыть"));
        assertTrue("Dialog did not close",device.wait(Until.gone(selector),10000));
        device.waitForIdle();
    }
    private TableActivity resumedTableOrNull(){
        Collection<Activity> activities=ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED);
        for(Activity a:activities)if(a instanceof TableActivity)return (TableActivity)a;
        return null;
    }
    private TableActivity activeTable(){
        TableActivity t=resumedTableOrNull();
        if(t!=null)return t;
        throw new AssertionError("No resumed table");
    }
    private Button findCell(View v,String name){
        return DeviceChecks.button(v,name);
    }
    private void assertTextFits(android.widget.TextView v){
        android.text.Layout layout=v.getLayout();
        assertNotNull("Text layout missing: "+v.getText(),layout);
        assertTrue("No text lines: "+v.getText(),layout.getLineCount()>0);
        int height=v.getHeight()-v.getCompoundPaddingTop()-v.getCompoundPaddingBottom();
        assertTrue("Text vertically clipped: "+v.getText()+" layout="+layout.getHeight()+" available="+height,layout.getHeight()<=height);
        int width=v.getWidth()-v.getCompoundPaddingLeft()-v.getCompoundPaddingRight();
        assertTrue("No actual text viewport: "+v.getText(),width>0);
        for(int i=0;i<layout.getLineCount();i++){
            assertEquals("Text ellipsized: "+v.getText(),0,layout.getEllipsisCount(i));
            // A singleLine horizontally-scrolling TextView may report a
            // virtual layout width far larger than its actual visible width.
            assertTrue("Text horizontally clipped: "+v.getText()+" line="+layout.getLineWidth(i)+" available="+width,
                layout.getLineWidth(i)<=width+1f&&layout.getLineLeft(i)>=-1f&&layout.getLineRight(i)<=width+1f);
        }
        assertEquals("Text not fully laid out: "+v.getText(),v.getText().length(),layout.getLineEnd(layout.getLineCount()-1));
    }
    private void collectButtons(View v,List<Button> out){
        if(v instanceof Button)out.add((Button)v);
        if(v instanceof android.view.ViewGroup){android.view.ViewGroup g=(android.view.ViewGroup)v;for(int i=0;i<g.getChildCount();i++)collectButtons(g.getChildAt(i),out);}
    }
    private UiObject2 homeAction(String name) throws Exception {
        // Settings can disappear before Home has focus again. A ScrollView whose
        // contents fit may expose no scrollable accessibility node at all.
        long until=android.os.SystemClock.elapsedRealtime()+10000;
        boolean[] ready={false},requested={false};
        String[] state={"waiting for Home"};
        try{
            do{
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    state[0]="no resumed Home";
                    for(Activity a:ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED)){
                        if(!(a instanceof HomeActivity)||a.isFinishing())continue;
                        View decor=a.getWindow().getDecorView();
                        state[0]="focused="+decor.hasWindowFocus()+" layoutPending="+decor.isLayoutRequested();
                        if(!decor.hasWindowFocus()||decor.isLayoutRequested())continue;
                        Button button=findCell(decor,name);
                        if(button==null||!button.isShown()){state[0]+=" button missing or hidden";continue;}
                        int w=button.getWidth(),h=button.getHeight();
                        if(w<=0||h<=0)continue;
                        Rect visible=new Rect();
                        ready[0]=button.getGlobalVisibleRect(visible)&&visible.width()==w&&visible.height()==h;
                        state[0]+=" button="+w+"x"+h+" visible="+visible+" requested="+requested[0];
                        if(!ready[0]&&!requested[0]){
                            requested[0]=true;
                            button.requestRectangleOnScreen(new Rect(0,0,w,h),true);
                        }
                        return;
                    }
                });
                if(ready[0])break;
                Thread.sleep(100);
            }while(android.os.SystemClock.elapsedRealtime()<until);
            DiagnosticProbe.note("home-action "+name+" "+state[0]);
            assertTrue("Home action not fully visible: "+name+" "+state[0],ready[0]);
            // Reacquire through accessibility and let the caller perform one real tap.
            UiObject2 action=text(name);
            assertTrue("Inactive home action: "+name,action.isEnabled()&&action.isClickable());
            return action;
        }catch(AssertionError|RuntimeException failure){
            DiagnosticProbe.activities("home-action-failed");
            DiagnosticProbe.snapshot(device,"home-action-failed");
            throw failure;
        }
    }
    // Called on the UI thread, once per live screen in the dedicated large-font invocation.
    private void recordFontScale(Activity activity,String screen){
        String requested=InstrumentationRegistry.getArguments().getString("font_scale");
        if(requested==null)return;
        float actual=activity.getResources().getConfiguration().fontScale;
        assertEquals("Unexpected font fixture","1.3",requested);
        assertEquals("Font scale did not apply to "+screen,1.3f,actual,.001f);
        File file=new File(activity.getCacheDir(),"wp11-font-scale.txt");
        try(java.io.FileOutputStream out=new java.io.FileOutputStream(file,true)){
            out.write((screen+"="+actual+"\n").getBytes(java.nio.charset.StandardCharsets.UTF_8));
        }catch(java.io.IOException failure){
            throw new AssertionError("Could not record live font scale",failure);
        }
    }

    // Set rotation only after the app owns a visible, focused Home window.
    void launchPortraitHome() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());
        assertNotNull("Missing Home launcher",launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
        launchHome(launch,false);
    }

    void openPortraitHomeSettings() throws Exception {
        try{
            launchPortraitHome();
            homeAction("Настройки");DeviceChecks.tapFocused(device,"Настройки",()->DeviceChecks.homeButton("Настройки"));
        }catch(Exception|AssertionError failure){
            DiagnosticProbe.activities("settings-home");
            DiagnosticProbe.note("settings-home foreground="+device.getCurrentPackageName()
                +" rotation="+device.getDisplayRotation());
            throw failure;
        }
    }

    @Test public void homeMenuTextFits() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch,false);
        text("Учебный стол");device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            HomeActivity home=null;
            for(Activity a:ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED))if(a instanceof HomeActivity)home=(HomeActivity)a;
            assertNotNull("No resumed home",home);
            recordFontScale(home,"homeMenuTextFits");
            List<Button> buttons=new ArrayList<>();collectButtons(home.getWindow().getDecorView(),buttons);
            Set<String> expected=new HashSet<>(Arrays.asList("Игровой стол","Учебный стол","Архив раздач","Статистика","Лаборатория","Настройки","Язык и термины"));
            Set<String> actual=new HashSet<>();for(Button b:buttons)actual.add(b.getText().toString());
            assertEquals("All menu actions",expected,actual);assertEquals(expected.size(),buttons.size());
            for(Button b:buttons)assertTextFits(b);
        });
        proof(c,"00-home-menu");
        UiObject2 about=device.wait(Until.findObject(By.pkg(PKG).desc("О программе")),10000);
        assertNotNull("Missing About logo",about);assertTrue(about.isClickable()&&about.isEnabled());
        about.click();text("«Хода нет, ходи с бубей»");device.pressBack();text("Игровой стол");
        homeAction("Лаборатория").click();text("Устройство и нагрузка");text("Диагностика движка");
        text("Исследовательская консоль");text("Автоматические эксперименты");text("Парные эксперименты");cancelDialog();
        homeAction("Настройки");DeviceChecks.tapFocused(device,"Настройки",()->DeviceChecks.homeButton("Настройки"));
        assertTrue("Settings editor missing",device.wait(Until.hasObject(By.res(PKG,"settings_scroll")),10000));
        text("Четыре цвета мастей");cancelDialog();
        homeAction("Язык и термины").click();text("Язык интерфейса · русский");
        launchHome(launch,false);
        homeAction("Учебный стол").click();text("Закрытые карты · обычная тренировка");
        text("Дополнительные упражнения (переходный режим)");text("Автоматические эксперименты · прежний режим");
        text("Источники и редактор");
        tapChoice("Учебный стол","Открытые карты · точный расчёт",1);text("Выбрать контракт");dismissFullscreenEducation();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse(t.competitive);assertTrue(t.openTraining());assertFalse(t.auctionMode());
            try{
                assertFalse(t.model.getJSONArray("hands").isNull(1));assertFalse(t.model.getJSONArray("hands").isNull(2));
                t.paused=true;t.mode=2;t.load();t.discard=Long.lowestOneBit(t.model.optLong("own"));
                t.discard|=Long.lowestOneBit(t.model.optLong("own")&~t.discard);t.load();
                // Exercise exact evaluation at a small nonterminal human
                // position, using the existing native replay rather than
                // fabricating the model or altering solver outputs.
                long seed=t.seed,analysis=t.analysis,discard=t.discard;int leader=t.leader;
                for(int n=0;n<29&&(!t.humanDecision()||n<24);n++){
                    int seat=t.next();long hand=t.model.getJSONArray("hands").getLong(seat),legal=hand;
                    JSONArray table=t.model.getJSONArray("table");
                    if(table.length()!=0){
                        long led=255L<<(8*(table.getInt(0)/8)),trump=255L<<16;
                        if((hand&led)!=0)legal=hand&led;
                        else if((hand&trump)!=0)legal=hand&trump;
                    }
                    int card=Long.numberOfTrailingZeros(legal);assertTrue(card<32);t.path.add(card);t.load();
                }
                assertTrue(t.humanDecision());
                JSONObject exact=t.read(1);assertEquals(1,exact.getInt("analysisCount"));assertTrue(exact.getBoolean("analysisExact"));
                assertTrue((exact.getLong("legal")&(1L<<exact.getInt("recommendation")))!=0);
                JSONObject closed=new JSONObject(TableActivity.state(seed,analysis,leader,2,discard,t.moves(),8,false,0));
                assertTrue(closed.getJSONArray("hands").isNull(1));assertTrue(closed.getJSONArray("hands").isNull(2));
            }catch(Exception e){throw new AssertionError(e);}
        });
        proof(c,"00-open-training");
        text("‹ Меню").click();text("Учебный стол");
    }
    @Test public void actualCardSuitColours() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");dismissFullscreenEducation();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();boolean saved=t.four;
            int[] four={0xff20242c,0xffb32c39,0xff1d5aa8,0xff21804f};
            try{
                for(boolean palette:new boolean[]{true,false}){
                    t.four=palette;
                    for(int suit=0;suit<4;suit++){
                        int expected=palette?four[suit]:four[suit==1||suit==2?1:0];
                        android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(100,140,android.graphics.Bitmap.Config.ARGB_8888);
                        t.paintCard(new android.graphics.Canvas(image),new android.graphics.RectF(0,0,100,140),8*suit,true,false);
                        int rankPixels=0,suitPixels=0;
                        for(int y=8;y<125;y++)for(int x=8;x<92;x++){
                            int pixel=image.getPixel(x,y);
                            if(pixel==expected){if(y<46)rankPixels++;else if(y>50)suitPixels++;}
                            // No solid pixel in another palette colour inside the face.
                            for(int other:four)if(other!=expected)assertNotEquals("Wrong card ink suit="+suit+" y="+y,other,pixel);
                        }
                        assertTrue("Rank ink missing suit="+suit,rankPixels>30);
                        assertTrue("Symbol ink missing suit="+suit,suitPixels>300);
                        image.recycle();
                    }
                }
            }finally{t.four=saved;}
        });
    }
    private void assertTalonPresentation(boolean revealed){
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            int[] cards=t.board.talonCards();
            assertEquals("Two talon cards",2,cards.length);
            long visible=t.model.optLong("talon");
            if(revealed){
                assertEquals("Public talon",2,Long.bitCount(visible));
                assertTrue(cards[0]>=0&&cards[1]>=0&&cards[0]!=cards[1]);
                assertEquals(visible,(1L<<cards[0])|(1L<<cards[1]));
            }else{
                assertEquals("Hidden public talon",0L,visible);
                assertArrayEquals(new int[]{-1,-1},cards);
            }
            int w=t.board.getWidth(),h=t.board.getHeight();assertTrue("Board dimensions invalid: deal="+t.dealNumber+", leader="+t.leader+", phase="+t.phase()+", width="+w+", height="+h,w>0&&h>0);
            float top=t.board.trickTop(h);
            float bottom=t.board.trickBottom(h);
            android.graphics.RectF[] bounds=t.board.talonBounds(cards.length,w,top,bottom);
            android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(w,h,android.graphics.Bitmap.Config.ARGB_8888);
            t.board.draw(new android.graphics.Canvas(image));
            for(int i=0;i<2;i++){
                android.graphics.RectF b=bounds[i];
                assertTrue("Talon fully in board",b.left>=0&&b.top>=top&&b.right<=w&&b.bottom<=bottom);
                int ink=0,background=0;
                for(int y=(int)Math.ceil(b.top+b.height()*.38f);y<b.top+b.height()*.85f;y++)
                    for(int x=(int)Math.ceil(b.left+b.width()*.15f);x<b.right-b.width()*.15f;x++){
                        int pixel=image.getPixel(x,y);
                        if(revealed&&pixel==t.ink(cards[i]))ink++;
                        if(pixel==(revealed?TableActivity.IVORY:0xff253b5b))background++;
                    }
                assertTrue("Talon background visible",background>0);
                if(revealed)assertTrue("Actual suit pixels visible",ink>0);
            }
            image.recycle();
        });
    }
    private UiObject2 toolbar(String label){
        UiObject2 v=device.wait(Until.findObject(By.pkg(PKG).desc(label)),15000);
        assertNotNull("Missing toolbar action: "+label,v);return v;
    }
    private void tapToolbar(String label){
        toolbar(label); // Preserve public accessibility discovery.
        DeviceChecks.tapFocused(device,label,()->DeviceChecks.tableAction(label));
    }
    // Each toolbar transition has a named, observable destination. Keep
    // the original user-facing assertions inside the same failure boundary.
    private enum ToolbarDestination {
        HINT, SCORE, UNPIN, STATISTICS, TRAINING, SETTINGS, GAME_RETURN, GAME_CHOICE, SHARE
    }

    @FunctionalInterface
    private interface ToolbarCheck { void verify() throws Exception; }

    private View dialogDecor(android.app.AlertDialog dialog){
        return dialog==null||dialog.getWindow()==null?null:dialog.getWindow().getDecorView();
    }

    private boolean focusedDialog(android.app.AlertDialog dialog){
        return dialog!=null&&dialog.isShowing()&&DeviceChecks.readyWindow(dialogDecor(dialog));
    }

    // Called on the main thread. A generic app text match is not sufficient:
    // tie the expected destination to the original table or its successor.
    private boolean toolbarDestinationReached(TableActivity source,ToolbarDestination expected){
        TableActivity current=resumedTableOrNull();
        if(expected==ToolbarDestination.STATISTICS){
            for(Activity a:ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED))
                if(a instanceof StatisticsActivity&&!a.isFinishing()
                        &&DeviceChecks.readyWindow(a.getWindow().getDecorView()))return true;
            return false;
        }
        if(current==null||current.isFinishing())return false;
        if(expected==ToolbarDestination.TRAINING||expected==ToolbarDestination.GAME_RETURN)
            return current!=source&&current.competitive==(expected==ToolbarDestination.GAME_RETURN)
                    &&current.foreground&&current.sessionReady
                    &&DeviceChecks.readyWindow(current.getWindow().getDecorView());
        if(current!=source)return false;
        switch(expected){
            case HINT:
                return focusedDialog(current.hintDialog)
                        &&DeviceChecks.exactTextView(dialogDecor(current.hintDialog),
                            "Закрепить панель анализа") instanceof android.widget.CheckBox;
            case SETTINGS:
                return focusedDialog(current.settingsDialog)
                        &&current.settingsDialog.findViewById(R.id.settings_scroll)!=null;
            case SCORE:
                Button close=DeviceChecks.focusedDialogButton(android.R.id.button1,"Закрыть");
                String title=(current.competitive?current.profileName()+" · ":"")+"Пуля · гора · висты";
                return close!=null&&DeviceChecks.exactTextView(close.getRootView(),title)!=null;
            case UNPIN:
                return !current.pinAnalysis&&current.side.getVisibility()==View.GONE
                        &&DeviceChecks.readyWindow(current.getWindow().getDecorView())
                        &&!current.board.isLayoutRequested();
            case GAME_CHOICE:
                return DeviceChecks.focusedChoiceRow("Конвенция","Сочи",0)!=null;
            case SHARE:
                return DeviceChecks.focusedChoiceRow("Поделиться раздачей","Запись раздачи",0)!=null;
            default:
                throw new AssertionError("Unhandled toolbar destination: "+expected);
        }
    }

    private String toolbarViewState(View view){
        if(view==null)return "absent";
        Rect visible=new Rect();
        boolean intersects=view.getGlobalVisibleRect(visible);
        int[] point=new int[2];view.getLocationOnScreen(point);
        Rect bounds=new Rect(point[0],point[1],point[0]+view.getWidth(),point[1]+view.getHeight());
        return view.getClass().getSimpleName()+" attached="+view.isAttachedToWindow()
                +" shown="+view.isShown()+" focus="+view.hasWindowFocus()
                +" enabled="+view.isEnabled()+" clickable="+view.isClickable()
                +" screenBounds="+bounds+" visibleRect="+visible+" intersectsViewport="+intersects
                +" fullyVisible="+(intersects&&visible.width()==view.getWidth()&&visible.height()==view.getHeight())
                +" pendingLayout="+view.isLayoutRequested();
    }

    // No model, card, session, or seed data in these state observations.
    // Log the actual hint checkbox even if it is outside the visible viewport.
    private void recordToolbarState(String site,String phase,String label,ToolbarDestination expected){
        try{
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=resumedTableOrNull();
                String prefix="toolbar "+site+" "+phase+" expected="+expected;
                StringBuilder windows=new StringBuilder();
                for(View root:android.view.inspector.WindowInspector.getGlobalWindowViews())
                    windows.append(root.getClass().getSimpleName()).append(":attached=")
                        .append(root.isAttachedToWindow()).append(",focus=").append(root.hasWindowFocus())
                        .append(",size=").append(root.getWidth()).append("x").append(root.getHeight()).append(";");
                DiagnosticProbe.note(prefix+" windows="+windows);
                if(t==null){DiagnosticProbe.note(prefix+" table=absent");return;}
                DiagnosticProbe.note(prefix+" table="+(t.competitive?"game":"training")
                        +" foreground="+t.foreground+" sessionReady="+t.sessionReady
                        +" busy="+t.busy+" auto="+t.auto+" paused="+t.paused+" pinned="+t.pinAnalysis
                        +" hintShowing="+(t.hintDialog!=null&&t.hintDialog.isShowing())
                        +" settingsShowing="+(t.settingsDialog!=null&&t.settingsDialog.isShowing()));
                DiagnosticProbe.note(prefix+" action="+toolbarViewState(DeviceChecks.tableAction(label)));
                if(expected==ToolbarDestination.HINT){
                    View root=dialogDecor(t.hintDialog);
                    DiagnosticProbe.note(prefix+" hintDecor="+toolbarViewState(root)
                            +" pinCheckbox="+toolbarViewState(DeviceChecks.exactTextView(root,"Закрепить панель анализа")));
                }else if(expected==ToolbarDestination.SETTINGS){
                    DiagnosticProbe.note(prefix+" editor="+toolbarViewState(t.settingsDialog==null?null:
                            t.settingsDialog.findViewById(R.id.settings_scroll)));
                }
            });
        }catch(AssertionError|RuntimeException observationError){
            DiagnosticProbe.note("toolbar "+site+" "+phase+" observation unavailable: "
                    +observationError.getClass().getSimpleName());
        }
    }

    private void observedToolbar(String site,String label,ToolbarDestination expected) throws Exception {
        observedToolbar(site,label,expected,()->{});
    }

    private void observedToolbar(String site,String label,ToolbarDestination expected,ToolbarCheck check) throws Exception {
        TableActivity[] source=new TableActivity[1];
        String phase="before-touch";
        long start=android.os.SystemClock.elapsedRealtime();
        try{
            recordToolbarState(site,phase,label,expected);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                source[0]=activeTable();
                assertFalse("Toolbar destination already present: "+site,toolbarDestinationReached(source[0],expected));
            });
            phase="inject-touch";
            tapToolbar(label); // Exactly one physical touch; never retry or performClick.
            phase="await-destination";
            recordToolbarState(site,"touch-returned",label,expected);
            DeviceChecks.await("Toolbar transition missing: "+site+" -> "+expected,
                    ()->DeviceChecks.onMain(()->toolbarDestinationReached(source[0],expected)));
            recordToolbarState(site,"destination-observed",label,expected);
            phase="verify-destination-content";
            check.verify();
            DiagnosticProbe.note("toolbar "+site+" verified expected="+expected
                    +" elapsedMs="+(android.os.SystemClock.elapsedRealtime()-start));
        }catch(AssertionError|Exception failure){
            // Preserve the original assertion even if a diagnostic channel fails.
            try{
                DiagnosticProbe.note("toolbar "+site+" failed phase="+phase+" expected="+expected
                        +" exception="+failure.getClass().getSimpleName());
            }catch(AssertionError|RuntimeException diagnosticError){}
            // Capture directly from the device before asking the main thread
            // for state; a blocked UI must not prevent the window capture.
            try{DiagnosticProbe.snapshot(device,"toolbar-"+site+"-failed");}
            catch(AssertionError|RuntimeException diagnosticError){}
            try{recordToolbarState(site,"failed",label,expected);}
            catch(AssertionError|RuntimeException diagnosticError){}
            try{DiagnosticProbe.activities("toolbar-"+site+"-failed");}
            catch(AssertionError|RuntimeException diagnosticError){}
            throw failure;
        }
    }

    private void pinPanel(){
        String label="Закрепить панель анализа";
        text(label);
        DeviceChecks.tapFocused(device,label,()->DeviceChecks.focusedTextAction(label));
        DeviceChecks.await("Analysis panel did not pin",()->DeviceChecks.onMain(()->{
            TableActivity t=resumedTableOrNull();
            return t!=null&&t.pinAnalysis&&t.side.getVisibility()==View.VISIBLE;
        }));
    }
    private void tapChoice(String title,String label,int index){
        text(label); // Preserve public accessibility discovery.
        DeviceChecks.tapChoice(device,title,label,index);
    }

    private View settingsControl(int id){
        TableActivity t=resumedTableOrNull();
        if(t==null||t.settingsDialog==null||!t.settingsDialog.isShowing())return null;
        View form=t.settingsDialog.findViewById(R.id.settings_scroll);
        return form==null?null:form.findViewById(id);
    }

    private boolean settingsReady(){
        TableActivity t=resumedTableOrNull();
        return t!=null&&t.settingsDialog!=null&&t.settingsDialog.isShowing()
                &&DeviceChecks.readyWindow(t.settingsDialog.getWindow().getDecorView());
    }

    private void selectSetting(String resource,int id,String choice,int index) throws Exception {
        android.widget.Spinner[] original=new android.widget.Spinner[1];
        String[] title=new String[1];
        try{
            DeviceChecks.await("Settings window not focused: "+resource,()->DeviceChecks.onMain(this::settingsReady));
            UiScrollable list=new UiScrollable(new UiSelector().resourceId(PKG+":id/settings_scroll"));
            assertTrue("Setting not reachable: "+resource,list.scrollIntoView(new UiSelector().resourceId(PKG+":id/"+resource)));
            UiObject2 control=device.wait(Until.findObject(By.res(PKG,resource)),10000);
            assertNotNull("Missing setting: "+resource,control);
            DeviceChecks.reveal(resource,()->settingsControl(id));
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                View found=settingsControl(id);
                assertTrue("Expected Spinner: "+resource,found instanceof android.widget.Spinner);
                original[0]=(android.widget.Spinner)found;
                assertNotNull("Missing choice dialog title: "+resource,original[0].getPrompt());
                title[0]=original[0].getPrompt().toString();
                assertEquals("Unexpected setting adapter choice: "+resource,choice,String.valueOf(original[0].getAdapter().getItem(index)));
                assertTrue("Choice must change the staged value: "+resource,index!=original[0].getSelectedItemPosition());
            });
            DeviceChecks.tapFocused(device,resource,()->settingsControl(id)==original[0]?original[0]:null);
            tapChoice(title[0],choice,index);
            DeviceChecks.await("Choice not applied: "+resource,()->DeviceChecks.onMain(()->{
                if(!settingsReady()||settingsControl(id)!=original[0])return false;
                return original[0].getSelectedItemPosition()==index
                        &&choice.equals(String.valueOf(original[0].getSelectedItem()));
            }));
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertNotNull(t.settingsDialog);assertTrue(t.settingsDialog.isShowing());
                android.widget.Spinner spinner=t.settingsDialog.findViewById(id);
                assertNotNull(spinner);assertSame(original[0],spinner);
                assertEquals("Choice not applied: "+resource,index,spinner.getSelectedItemPosition());
                assertEquals(choice,spinner.getSelectedItem().toString());
            });
            DiagnosticProbe.note("settings-choice observed "+resource+" index="+index);
        }catch(AssertionError|RuntimeException failure){
            DiagnosticProbe.activities("settings-choice-failed");
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                View view=settingsControl(id);
                DiagnosticProbe.note("settings-choice failed resource="+resource+" requested="+index
                    +" observed="+(view instanceof android.widget.Spinner?((android.widget.Spinner)view).getSelectedItemPosition():-1)
                    +" editorFocused="+settingsReady()+" originalSpinner="+(view!=null&&view==original[0]));
            });
            DiagnosticProbe.snapshot(device,"settings-choice-failed");
            throw failure;
        }
    }
    @Test public void onDemandPanels() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Сделать заявку");dismissFullscreenEducation();device.waitForIdle();
        final String[] before={""};final int[] width={0};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(View.GONE,t.side.getVisibility());assertFalse(t.pinAnalysis);
            width[0]=t.board.getWidth();assertTrue(width[0]>0);before[0]=tableStateOnMain(t);
            assertToolbarFits(t);
            assertFalse("Hidden talon exported",t.shareText().contains("Прикуп"));
            assertFalse("Private seed exported",t.shareText().contains(Long.toString(t.seed)));
            assertFalse("Private analysis seed exported",t.shareText().contains(Long.toString(t.analysis)));
            assertRestrictedSharing(t);
        });
        proof(c,"10-table-without-sidebar");
        observedToolbar("panels-hint-preview","Подсказка",ToolbarDestination.HINT,()->text("Закрепить панель анализа"));proof(c,"11-on-demand-hint");closeDialog();
        observedToolbar("panels-score","Пуля · гора · висты",ToolbarDestination.SCORE);proof(c,"12-on-demand-score");closeDialog();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(before[0],tableStateOnMain(t));assertEquals(width[0],t.board.getWidth());
        });
        observedToolbar("panels-pin","Подсказка",ToolbarDestination.HINT,()->pinPanel());closeDialog();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(View.VISIBLE,t.side.getVisibility());assertTrue(t.board.getWidth()<width[0]);assertEquals(before[0],tableStateOnMain(t));
        });
        try {
            observedToolbar("panels-unpin","Открепить панель анализа",ToolbarDestination.UNPIN,()->{
            DeviceChecks.await("Analysis panel did not unpin and restore the board", () -> DeviceChecks.onMain(()->{
                TableActivity t=resumedTableOrNull();
                return t!=null&&!t.pinAnalysis&&t.side.getVisibility()==View.GONE
                    &&!t.board.isLayoutRequested()&&t.board.getWidth()==width[0];
            }));
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertFalse(t.pinAnalysis);assertEquals(View.GONE,t.side.getVisibility());assertEquals(width[0],t.board.getWidth());assertEquals(before[0],tableStateOnMain(t));
            });
            DiagnosticProbe.note("analysis-unpin observed unchanged game and restored width");
            });
        } catch(AssertionError|RuntimeException failure){
            DiagnosticProbe.activities("analysis-unpin-failed");
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=resumedTableOrNull();
                if(t!=null)DiagnosticProbe.note("analysis-unpin pinned="+t.pinAnalysis+" sideVisibility="+t.side.getVisibility()
                    +" boardWidth="+t.board.getWidth()+" expectedWidth="+width[0]+" focus="+t.getWindow().getDecorView().hasWindowFocus());
            });
            DiagnosticProbe.snapshot(device,"analysis-unpin-failed");
            throw failure;
        }
        // Statistics is a read-only Activity, not an AlertDialog.
        observedToolbar("panels-statistics","Статистика",ToolbarDestination.STATISTICS,()->{
        text("Статистика");
        text("Игровой стол"); // Wait for the asynchronously loaded statistics.
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            assertTrue("Statistics screen did not resume",
                ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED)
                    .stream().anyMatch(a->a instanceof StatisticsActivity));
        });
        });
        // Run 100: UiAutomator returned false although TableActivity had already resumed.
        // The real postcondition, below, is authoritative; never send a second Back.
        DiagnosticProbe.activities("statistics-before-back");
        boolean backReported = device.pressBack();
        DiagnosticProbe.note("statistics-back-reported=" + backReported);
        DiagnosticProbe.activities("statistics-after-back");
        if (!backReported) {
            DiagnosticProbe.snapshot(device, "statistics-back-immediate");
            android.os.SystemClock.sleep(2000);
            DiagnosticProbe.activities("statistics-after-back-2s");
            DiagnosticProbe.snapshot(device, "statistics-back-2s");
        }
        try {
            text("Сделать заявку");
            InstrumentationRegistry.getInstrumentation().waitForIdleSync();
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                assertFalse("Statistics still resumed",
                    ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED)
                        .stream().anyMatch(a->a instanceof StatisticsActivity));
                assertNotNull("Game table did not resume after Back",resumedTableOrNull());
            });
        } catch (AssertionError | RuntimeException failure) {
            DiagnosticProbe.activities("statistics-navigation-failed");
            DiagnosticProbe.snapshot(device, "statistics-navigation-failed");
            throw failure;
        }
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            assertEquals("Statistics changed the game",before[0],tableStateOnMain(t));
            assertEquals(width[0],t.board.getWidth());
        });
        observedToolbar("panels-training","Тренировка",ToolbarDestination.TRAINING,()->text("Выбрать контракт"));device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse(t.competitive);assertEquals(0xff164936,t.felt);
            assertTrue(t.autoStepDelay()>0&&t.autoTrickDelay()>0);assertToolbarFits(t);
        });
        proof(c,"14-training-mode");
        observedToolbar("panels-settings","Настройки",ToolbarDestination.SETTINGS);
        selectSetting("settings_budget",R.id.settings_budget,"Углублённый анализ",2);
        UiScrollable budgetScroll=new UiScrollable(new UiSelector().resourceId(PKG+":id/settings_scroll"));
        assertTrue("Analysis budget explanation not reachable",budgetScroll.scrollIntoView(new UiSelector().textContains("128 случайных")));
        assertNotNull("Analysis budget explanation missing",device.wait(Until.findObject(By.pkg(PKG).textContains("128 случайных")),10000));
        proof(c,"19-analysis-depth");
        selectSetting("settings_speed",R.id.settings_speed,"Медленно",2);
        selectSetting("settings_surface",R.id.settings_surface,"Бордовый",2);
        assertTrue("Build identity not reachable",budgetScroll.scrollIntoView(new UiSelector().resourceId(PKG+":id/settings_build_identity")));
        UiObject2 revision=device.wait(Until.findObject(By.res(PKG,"settings_build_identity")),10000);
        assertNotNull("Missing build identity",revision);
        assertEquals("Preferans Lab "+BuildConfig.VERSION_NAME+"\nRevision: "+BuildConfig.SOURCE_REVISION,revision.getText());
        assertEquals(EngineDiagnosticsActivity.nativeRevision(),BuildConfig.SOURCE_REVISION);
        proof(c,"24-build-identity");
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertNotNull(t.settingsDialog);
            for(int id:new int[]{R.id.settings_budget,R.id.settings_speed,R.id.settings_surface}){
                android.widget.Spinner spinner=t.settingsDialog.findViewById(id);
                assertNotNull(spinner);assertEquals("Staged setting reset: "+id,2,spinner.getSelectedItemPosition());
            }
            assertEquals("Changes must not apply before Save",32,t.samples);
            Button save=t.settingsDialog.getButton(android.content.DialogInterface.BUTTON_POSITIVE);
            assertTrue("Wrong dialog action","Сохранить".equalsIgnoreCase(save.getText().toString()));
            assertTrue(save.isEnabled());Rect visible=new Rect();
            assertTrue(save.getGlobalVisibleRect(visible));assertEquals(save.getWidth(),visible.width());assertEquals(save.getHeight(),visible.height());
        });
        proof(c,"24-settings-before-save");
        DeviceChecks.tapFocused(device,"Сохранить",()->DeviceChecks.focusedDialogButton(android.R.id.button1,"Сохранить"));
        assertTrue("Settings dialog did not close",device.wait(Until.gone(By.res(PKG,"settings_scroll")),10000));
        DeviceChecks.await("Settings save did not return to focused table",()->DeviceChecks.onMain(()->{
            TableActivity t=resumedTableOrNull();
            return t!=null&&t.settingsDialog==null&&DeviceChecks.readyWindow(t.getWindow().getDecorView());
        }));
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertNull(t.settingsDialog);assertEquals(128,t.samples);assertEquals(2,t.autoSpeed);assertEquals(600,t.autoStepDelay());assertEquals(1200,t.autoTrickDelay());assertEquals(0xff633641,t.felt);
            android.content.SharedPreferences saved=c.getSharedPreferences("table",0);
            assertEquals(128,saved.getInt("samples",-1));assertEquals(2,saved.getInt("auto_speed",-1));assertEquals(0xff633641,saved.getInt("felt",0));
        });
        DiagnosticProbe.note("settings-save observed all three applied values and persistence");
        // Simulate the shared appearance preferences written in the other mode.
        // On return the existing competitive deal must survive unchanged.
        c.getSharedPreferences("table",0).edit().putBoolean("grouped",false).putBoolean("four",false).putInt("rankMode",2).putString("suits","2301").commit();
        observedToolbar("panels-game-return","Игра",ToolbarDestination.GAME_RETURN,()->text("Сделать заявку"));device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.competitive);assertEquals(before[0],tableStateOnMain(t));assertEquals(width[0],t.board.getWidth());assertEquals(0xff633641,t.felt);assertEquals(128,t.samples);assertEquals(2,t.autoSpeed);assertFalse(t.grouped);assertFalse(t.four);assertEquals(2,t.rankMode);assertArrayEquals(new int[]{2,3,0,1},t.order);assertToolbarFits(t);
        });
        proof(c,"15-play-mode-restored");
    }
    @Test public void trainingAuctionAndAllPass() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putBoolean("auto_forced",false).putInt("samples",8).putInt("auto_speed",0).commit();
        String ledgerBefore=c.getSharedPreferences(TableActivity.SESSION,0).getString("state",null);
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Торговля");
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse(t.auctionMode());assertTrue(t.mode<0);
            assertEquals("Выберите режим тренировки.",t.status.getText().toString());
            String prompt=t.detail.getText().toString();
            for(String option:new String[]{"Выбрать контракт — игра без торговли","Торговля — обычный аукцион","Пас / Распасовка — тренировка распасовки"})assertTrue(prompt.contains(option));
            for(String action:new String[]{"Выбрать контракт","Торговля","Пас / Распасовка"})assertNotNull(findCell(t.actions,action));
        });
        observedToolbar("training-mode-help","Подсказка",ToolbarDestination.HINT,()->
            assertTrue(device.wait(Until.hasObject(By.pkg(PKG).textContains("Торговля — обычный аукцион")),10000)));closeDialog();
        text("Торговля").click();text("Сделать заявку");
        observedToolbar("training-bid-hint","Подсказка",ToolbarDestination.HINT,()->
            assertTrue(device.wait(Until.hasObject(By.pkg(PKG).textStartsWith("Рекомендуемая заявка")),15000)));
        closeDialog();text("Сделать заявку").click();selectContract("6 ♠");
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse(t.competitive);assertTrue(t.practiceAuction);assertEquals(Integer.valueOf(0),t.auction.get(0));
        });
        // Start a fresh forced all-pass training deal, not three actual bids.
        text("‹ Меню").click();text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Пас / Распасовка").click();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.raspas());assertTrue(t.playing());assertFalse(t.selecting());
            assertEquals(Arrays.asList(-1,-1,-1),t.auction);assertEquals(10,Long.bitCount(t.model.optLong("own")));
            assertEquals(1,t.board.talonCards().length);assertEquals(0,t.path.size());
        });
        // Pin using the real dialog, then observe every recommendation displayed
        // by the panel before autoplay consumes it. No polling race with fast auto.
        observedToolbar("training-raspas-pin","Подсказка",ToolbarDestination.HINT,()->pinPanel());closeDialog();
        final Map<Integer,Integer> shown=new LinkedHashMap<>();
        final Set<Integer> forced=new LinkedHashSet<>();
        final List<String> defects=new ArrayList<>();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.pinAnalysis);
            Runnable observe=()->{
                if(!t.currentAdvice()||!t.detail.getText().toString().equals(t.adviceText))return;
                int index=t.path.size();
                Integer old=shown.putIfAbsent(index,t.adviceCard);
                if(old!=null&&old.intValue()!=t.adviceCard)defects.add("Different advice for same position "+index);
                if(Long.bitCount(t.model.optLong("legal"))==1){
                    forced.add(index);
                    if(!t.adviceText.startsWith("Обязательный ход")||t.adviceText.contains("не гарантия")||t.adviceText.contains("Эвристика"))
                        defects.add("Misleading forced-move message at "+index+": "+t.adviceText);
                }
            };
            t.detail.addTextChangedListener(new android.text.TextWatcher(){
                public void beforeTextChanged(CharSequence s,int start,int count,int after){}
                public void onTextChanged(CharSequence s,int start,int before,int count){observe.run();}
                public void afterTextChanged(android.text.Editable e){}
            });
            observe.run();
        });
        proof(c,"17-training-raspas");text("Авто").click();
        assertTrue("Raspas did not finish",device.wait(Until.hasObject(By.text("Следующая раздача")),180000));
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.done());assertTrue(t.raspas());assertFalse(t.auto);assertEquals(30,t.path.size());
            assertNotNull(t.review.distribution);assertEquals(0,t.review.distribution.optLong("discard"));assertReviewGeometry(t);
            assertPlayedExport(t);
            JSONArray tricks=t.model.optJSONArray("tricks");assertEquals(10,tricks.optInt(0)+tricks.optInt(1)+tricks.optInt(2));
            assertTrue(t.backButton.isEnabled());
            assertEquals("Live advice defects",Collections.emptyList(),defects);
            assertEquals("Each of the ten human turns must have a current displayed hint",10,shown.size());
            assertFalse("At least the final human move is forced",forced.isEmpty());
            for(Map.Entry<Integer,Integer> recommendation:shown.entrySet())
                assertEquals("Autoplay diverged from displayed hint at "+recommendation.getKey(),recommendation.getValue(),t.path.get(recommendation.getKey().intValue()));
            // The final view must not retain an obsolete recommendation.
            assertFalse(t.currentAdvice());assertTrue(t.detail.getText().toString().startsWith("Результат раздачи"));
        });
        assertEquals("Training altered competitive session",ledgerBefore,c.getSharedPreferences(TableActivity.SESSION,0).getString("state",null));
        proof(c,"18-training-raspas-settlement");
        // Rewind to the last human decision. It must still be a forced move,
        // now with a fresh position-bound explanation.
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            do{t.rewind();}while(!t.humanDecision()&&!t.path.isEmpty());
            assertTrue(t.humanDecision());assertEquals(1,Long.bitCount(t.model.optLong("legal")));
            assertTrue(t.currentAdvice());assertTrue(t.detail.getText().toString().startsWith("Обязательный ход"));
            assertTrue(t.detail.getText().toString().contains("Повтор хода"));
        });
        proof(c,"20-forced-replay-advice");
    }
    private void assertHeaderGeometry(TableHeader h,boolean attached){
        List<Button> buttons=new ArrayList<>();collectButtons(h,buttons);
        assertEquals("Menu, both modes, wizard, pulya, stats, share, settings",8,buttons.size());
        List<View> controls=new ArrayList<>(buttons);controls.add(h.heading);
        List<Rect> bounds=new ArrayList<>();
        Rect extent=new Rect(0,0,h.getWidth(),h.getHeight());
        for(View v:controls){
            assertTrue("Empty control",v.getWidth()>0&&v.getHeight()>0);
            Rect r=new Rect(0,0,v.getWidth(),v.getHeight());
            h.offsetDescendantRectToMyCoords(v,r);
            assertTrue("Control exceeds header: "+r+" / "+extent,extent.contains(r));
            for(Rect prev:bounds)assertFalse("Header control overlap: "+prev+" / "+r,Rect.intersects(prev,r));
            bounds.add(r);
            if(attached){
                Rect global=new Rect();assertTrue("Toolbar control hidden",v.getGlobalVisibleRect(global));
                assertEquals(v.getWidth(),global.width());assertEquals(v.getHeight(),global.height());
            }
            if(v instanceof Button){
                int min=Math.round(TableHeader.MIN_TARGET_DP*h.getResources().getDisplayMetrics().density);
                assertTrue("Touch target too small: "+v.getContentDescription()+" "+r,r.width()>=min&&r.height()>=min);
            }
            if(v instanceof android.widget.TextView){
                android.widget.TextView label=(android.widget.TextView)v;
                if(label.getText().length()>0)assertTextFits(label);
            }
        }
        for(android.widget.TextView label:new android.widget.TextView[]{h.home,h.play,h.train,h.heading}){
            float min=android.util.TypedValue.applyDimension(android.util.TypedValue.COMPLEX_UNIT_SP,
                label==h.heading?TableHeader.HEADING_TEXT_SP:TableHeader.NAV_TEXT_SP,h.getResources().getDisplayMetrics());
            assertTrue("Label artificially shrunk: "+label.getText(),label.getTextSize()+.5f>=min);
        }
        assertTrue("Both or neither mode selected",h.play.isSelected()!=h.train.isSelected());
    }
    private void assertToolbarFits(TableActivity t){
        assertHeaderGeometry(t.tableHeader,true);
        assertEquals(t.competitive,t.tableHeader.play.isSelected());
        assertEquals(!t.competitive,t.tableHeader.train.isSelected());
    }

    @Test public void toolbarWidthAndFontScaleMatrix() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        final int[] cases={0};
        final String[] headings={"Сочи · Торговля · Пас · Раздача 1",
            "Ленинград · Закажите игру · 10 БК · Раздача 9999"};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            Runnable noop=()->{};
            for(int shortSide:new int[]{320,360,393,412,480})
            for(float scale:new float[]{1f,1.15f,1.3f,1.5f})
            for(boolean portrait:new boolean[]{false,true})
            for(boolean competitive:new boolean[]{false,true}){
                int longSide=Math.round(shortSide*16f/9f);
                int screenWidth=portrait?shortSide:longSide;
                android.content.res.Configuration cfg=new android.content.res.Configuration(c.getResources().getConfiguration());
                cfg.fontScale=scale;cfg.orientation=portrait?android.content.res.Configuration.ORIENTATION_PORTRAIT:android.content.res.Configuration.ORIENTATION_LANDSCAPE;
                cfg.screenWidthDp=screenWidth;cfg.screenHeightDp=portrait?longSide:shortSide;
                Context configured=c.createConfigurationContext(cfg);
                assertEquals(scale,configured.getResources().getConfiguration().fontScale,.001f);
                android.view.ContextThemeWrapper themed=new android.view.ContextThemeWrapper(configured,c.getTheme());
                TableHeader header=new TableHeader(themed,competitive,noop,noop,noop,noop,noop,noop,noop,noop);
                // The live root consumes 8dp padding on either side. Use
                // real Android text measurement, not an estimated glyph width.
                int w=Math.round((screenWidth-16)*header.getResources().getDisplayMetrics().density);
                for(String label:headings){
                    header.heading.setText(label);
                    header.measure(View.MeasureSpec.makeMeasureSpec(w,View.MeasureSpec.EXACTLY),
                        View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED));
                    header.layout(0,0,header.getMeasuredWidth(),header.getMeasuredHeight());
                    try{assertHeaderGeometry(header,false);}
                    catch(AssertionError e){throw new AssertionError("shortSide="+shortSide+" scale="+scale+
                        " portrait="+portrait+" competitive="+competitive+" heading="+label,e);}
                    assertEquals(competitive,header.play.isSelected());
                    cases[0]++;
                }
            }
        });
        assertEquals("Matrix coverage",160,cases[0]);
        android.util.Log.i("PreferansLab","Verified header width/font-scale matrix: "+cases[0]+" Android view measurements");
    }

    @Test public void tableHeaderLiveBothModes() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch,false);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Сделать заявку");
        for(boolean competitive:new boolean[]{true,false}){
            final TableActivity[] holder=new TableActivity[1];
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(competitive,t.competitive);holder[0]=t;
                recordFontScale(t,competitive?"tableHeaderLiveBothModes.game":"tableHeaderLiveBothModes.practice");
            });
            for(boolean portrait:new boolean[]{true,false}){
                if(holder[0].portraitLayout!=portrait)rotateTable(portrait,holder[0]);
                for(boolean pinned:new boolean[]{false,true}){
                    InstrumentationRegistry.getInstrumentation().runOnMainSync(()->activeTable().applyPanelPreference(pinned));
                    InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
                    InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                        TableActivity t=activeTable();assertSame(holder[0],t);assertEquals(competitive,t.competitive);
                        assertEquals(portrait,t.portraitLayout);assertEquals(pinned,t.pinAnalysis);
                        assertToolbarFits(t);
                    });
                    proof(c,"28-header-"+(competitive?"game":"practice")+"-"+(portrait?"portrait":"landscape")+"-"+(pinned?"pinned":"free"));
                }
            }
            if(competitive){observedToolbar("header-training","Тренировка",ToolbarDestination.TRAINING,()->text("Выбрать контракт"));}
        }
    }
    private String tableStateOnMain(TableActivity t){
        return t.seed+":"+t.analysis+":"+t.leader+":"+t.auction+":"+t.defence+":"+t.path+":"+t.discard+":"+t.selected+":"+t.declared+":"+Arrays.toString(t.pool)+":"+Arrays.toString(t.mountain)+":"+Arrays.deepToString(t.whists);
    }
    private void assertInitialContractLayout(){
        dismissFullscreenEducation();
        assertNotNull("Contract grid missing",device.wait(Until.findObject(By.res(PKG,"contract_scroll")),15000));
        device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertNotNull(t.contractDialog);
            ScrollView scroll=t.contractDialog.findViewById(R.id.contract_scroll);assertNotNull(scroll);
            assertEquals("Initial scroll position",0,scroll.getScrollY());
            List<Button> buttons=new ArrayList<>();collectButtons(scroll,buttons);
            assertEquals("All contract buttons",26,buttons.size());
            for(Button b:buttons){
                assertTextFits(b);
                String label=b.getText().toString();
                if(label.matches(".*[♠♥♦♣]")){
                    assertTrue("Missing vector span: "+label,b.getText() instanceof android.text.Spanned);
                    android.text.Spanned sp=(android.text.Spanned)b.getText();
                    assertEquals("Suit span: "+label,1,sp.getSpans(0,sp.length(),SuitGlyph.SymbolSpan.class).length);
                }
            }
            Button misere=findCell(scroll,"Мизер");assertNotNull(misere);
            // Check before any test-driven scrolling, including disabled cells.
            Rect visible=new Rect();
            assertTrue("Misere initially hidden",misere.getGlobalVisibleRect(visible));
            assertEquals("Misere clipped vertically",misere.getHeight(),visible.height());
            assertEquals("Misere clipped horizontally",misere.getWidth(),visible.width());
            // If all grid rows fit, every cell must be fully visible.
            if(scroll.getChildAt(0).getHeight()<=scroll.getHeight()){
                for(Button b:buttons){
                    assertTrue("Initially hidden: "+b.getText(),b.getGlobalVisibleRect(visible));
                    assertEquals("Initially clipped height: "+b.getText(),b.getHeight(),visible.height());
                    assertEquals("Initially clipped width: "+b.getText(),b.getWidth(),visible.width());
                }
            }
        });
    }
    private void dismissFullscreenEducation(){
        UiObject2 confirmation=device.findObject(By.pkg("com.android.systemui").text("Got it"));
        if(confirmation!=null){confirmation.click();device.waitForIdle();assertTrue("Full-screen education still visible",device.wait(Until.gone(By.pkg("com.android.systemui").text("Got it")),5000));}
    }
    private Rect contractCell(String s) throws UiObjectNotFoundException {
        dismissFullscreenEducation();
        UiObject2 container=device.wait(Until.findObject(By.res(PKG,"contract_scroll")),15000);
        assertNotNull("Contract grid missing",container);
        int[] dimensions=new int[2];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            assertNotNull("No active contract dialog",t.contractDialog);
            ScrollView scroll=t.contractDialog.findViewById(R.id.contract_scroll);
            assertNotNull(scroll);
            Button button=findCell(scroll,s);assertNotNull("Contract cell absent: "+s,button);
            assertTrue("Contract not enabled: "+s,button.isEnabled());
            dimensions[0]=button.getWidth();dimensions[1]=button.getHeight();
            Rect rect=new Rect(0,0,dimensions[0],dimensions[1]);
            scroll.offsetDescendantRectToMyCoords(button,rect);
            // Scroll the entire target into the viewport, not merely its first
            // visible pixels (UiScrollable.scrollIntoView stops at partial visibility).
            scroll.scrollTo(0,Math.max(0,rect.centerY()-scroll.getHeight()/2));
        });
        device.waitForIdle();
        // Inspect a current, fully laid-out button on the UI thread, not
        // an accessibility object that may expire during the scroll.
        Rect visible=new Rect();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertNotNull(t.contractDialog);
            ScrollView scroll=t.contractDialog.findViewById(R.id.contract_scroll);
            Button button=findCell(scroll,s);assertNotNull("Contract cell missing: "+s,button);
            assertTrue("Contract not visible: "+s,button.getGlobalVisibleRect(visible));
            assertEquals("Contract clipped horizontally: "+s,dimensions[0],visible.width());
            assertEquals("Contract clipped vertically: "+s,dimensions[1],visible.height());
            // getGlobalVisibleRect is root-relative; UiDevice.click is screen-relative.
            int[] xy=new int[2];button.getLocationOnScreen(xy);
            visible.set(xy[0],xy[1],xy[0]+dimensions[0],xy[1]+dimensions[1]);
        });
        return visible;
    }
    private void selectContract(String s) throws Exception {
        contractCell(s); // Keep the existing scroll and complete cell geometry assertions.
        DeviceChecks.tapFocused(device,"contract "+s,()->{
            TableActivity t=resumedTableOrNull();
            if(t==null||t.contractDialog==null||!t.contractDialog.isShowing())return null;
            View grid=t.contractDialog.findViewById(R.id.contract_scroll);
            return grid==null?null:findCell(grid,s);
        });
        assertTrue("Contract dialog did not close after selecting "+s,device.wait(Until.gone(By.res(PKG,"contract_scroll")),10000));
        DeviceChecks.await("Contract choice did not return focus: "+s,()->DeviceChecks.onMain(()->{
            TableActivity t=resumedTableOrNull();
            return t!=null&&(t.contractDialog==null||!t.contractDialog.isShowing())
                    &&DeviceChecks.readyWindow(t.getWindow().getDecorView());
        }));
        device.waitForIdle();
    }
    private String tableState(){
        final String[] out={""};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            out[0]="phase="+t.phase()+" next="+t.next()+" auction="+t.auction+" defence="+t.defence+
                " declared="+t.declared+" selected="+Long.bitCount(t.selected)+" discard="+Long.bitCount(t.discard)+
                " path="+t.path.size()+" busy="+t.busy+" auto="+t.auto+" paused="+t.paused+
                " status="+t.status.getText()+" detail="+t.detail.getText();
        });
        return out[0];
    }
    private void capture(Context c,String name) throws Exception {
        File dir=new File(c.getFilesDir(),"ui-proof");assertTrue(dir.isDirectory()||dir.mkdirs());
        device.waitForIdle();
        File png=new File(dir,name+".png"),xml=new File(dir,name+".xml");
        assertTrue("Could not save screenshot "+name,device.takeScreenshot(png));
        device.dumpWindowHierarchy(xml);
        // Use the shell process's stdin directly. Compound command strings
        // passed to executeShellCommand did not actually export the files.
        String directory="/data/local/tmp/preferans-ui-proof";
        device.executeShellCommand("mkdir -p "+directory);
        for(File f:new File[]{png,xml}){
            android.os.ParcelFileDescriptor[] fd=InstrumentationRegistry.getInstrumentation().getUiAutomation()
                .executeShellCommandRw("dd of="+directory+"/"+f.getName());
            try(java.io.OutputStream out=new android.os.ParcelFileDescriptor.AutoCloseOutputStream(fd[1]);
                java.io.InputStream in=new java.io.FileInputStream(f)){
                byte[] buf=new byte[8192];int n;while((n=in.read(buf))!=-1)out.write(buf,0,n);
            }
            try(java.io.InputStream in=new android.os.ParcelFileDescriptor.AutoCloseInputStream(fd[0])){while(in.read()!=-1){}}
            String size=device.executeShellCommand("wc -c "+directory+"/"+f.getName()).trim().split("\\s+")[0];
            assertEquals("Evidence export byte count: "+f.getName(),f.length(),Long.parseLong(size));
        }
    }
    private void proof(Context c,String name){try{capture(c,name);}catch(Exception e){throw new AssertionError("Evidence capture failed: "+name,e);}}
    @org.junit.Rule public org.junit.rules.TestWatcher evidence=new org.junit.rules.TestWatcher(){
        @Override protected void failed(Throwable e,org.junit.runner.Description d){
            try{android.util.Log.e("PreferansLab","Failure table state: "+tableState());}catch(Throwable ignored){}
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
    private void checkAnalysis(JSONObject r,int count,boolean exact) throws Exception {
        assertEquals(count,r.getInt("analysisCount"));assertEquals(exact,r.getBoolean("analysisExact"));
        JSONArray a=r.getJSONArray("analysis");assertTrue(a.length()>0);
        for(int i=0;i<a.length();++i){JSONObject m=a.getJSONObject(i);
            assertTrue(m.getInt("zero")>=0&&m.getInt("zero")<=count);
            assertTrue(m.getInt("votes")>=0&&m.getInt("votes")<=count);}
    }
    @Test public void hybridAnalysisMetadata() throws Exception {
        assertTrue(LabApplication.awaitEndgames(60));
        int[] empty={};long seed=20261201,analysis=123;
        // A closed opening is much larger than eight worlds.
        JSONObject prep=new JSONObject(TableActivity.state(seed,analysis,0,5,0,empty,8,false,0));
        long h=prep.getLong("own"),dead=Long.lowestOneBit(h);dead|=Long.lowestOneBit(h&~dead);
        JSONObject sampled=new JSONObject(TableActivity.state(seed,analysis,0,5,dead,empty,8,false,1));
        checkAnalysis(sampled,8,false);
        // Open defence after a defender's opening gives the declarer a unique world.
        prep=new JSONObject(TableActivity.state(seed,analysis,2,5,0,empty,8,true,0));
        h=prep.getLong("own");dead=Long.lowestOneBit(h);dead|=Long.lowestOneBit(h&~dead);
        JSONObject lead=new JSONObject(TableActivity.state(seed,analysis,2,5,dead,empty,8,true,2));
        int c=lead.getInt("recommendation");assertTrue(c>=0&&c<32);
        JSONObject exact=new JSONObject(TableActivity.state(seed,analysis,2,5,dead,new int[]{c},8,true,1));
        checkAnalysis(exact,1,true);
        JSONObject cp=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{0,-1,-1},0,-1,empty,empty,8,false,0));
        h=cp.getLong("own");dead=Long.lowestOneBit(h);dead|=Long.lowestOneBit(h&~dead);
        JSONObject ce=new JSONObject(TableActivity.competitiveState(seed,analysis,0,new int[]{0,-1,-1},dead,0,new int[]{1,1},empty,8,false,1));
        checkAnalysis(ce,8,false);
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
    private void clickCurrentCard(TableActivity t,int card){
        View v=t.hand.findViewWithTag("card-"+card);
        assertNotNull("Current card missing: "+t.cardName(card),v);
        assertTrue("Current card not visible/enabled: "+t.cardName(card),v.isShown()&&v.isEnabled());
        Rect visible=new Rect();
        assertTrue("Card outside viewport: "+t.cardName(card),v.getGlobalVisibleRect(visible));
        assertEquals("Card clipped width: "+t.cardName(card),v.getWidth(),visible.width());
        assertEquals("Card clipped height: "+t.cardName(card),v.getHeight(),visible.height());
        int oldPath=t.path.size();long oldSelected=t.selected;
        assertTrue("Card listener missing: "+t.cardName(card),v.performClick());
        assertTrue("Card click did not advance state: "+t.cardName(card),
            t.path.size()==oldPath+1||t.selected!=oldSelected);
    }
    @Test public void competitiveAuctionAndSettlement() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);
        text("Сделать заявку").click();assertInitialContractLayout();proof(c,"05-competitive-auction");
        // First hand is now random; choose an actually legal ordinary call
        // from the live auction, not a hard-coded opening rung.
        final String[] opening={null};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(0,t.next());assertEquals(0,t.phase());
            for(int b=0;b<=25;b++)if(b!=15&&t.allowed(b)){opening[0]=t.bidName(b);break;}
            assertNotNull("No legal ordinary call after the initial bot calls",opening[0]);
        });
        selectContract(opening[0]);
        android.util.Log.i("PreferansLab","After opening bid: "+tableState());
        // Drive the currently displayed legal controls on the main thread.
        // A live opponent can replace a view between UiAutomator's lookup
        // and click. Resolve and invoke a visible, enabled control in one UI
        // transaction instead. Do not retry an already-applied action.
        long deadline=android.os.SystemClock.elapsedRealtime()+180000;
        boolean gameplayProof=false;
        while(android.os.SystemClock.elapsedRealtime()<deadline){
            final boolean[] settledNow={false},playingNow={false},declareNow={false};
            final String[] declaration={null};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();
                if(t.done()){settledNow[0]=true;return;}
                if(t.busy||t.hold||t.next()!=0||t.hand.isLayoutRequested())return;
                String action=null;
                if(t.selecting()){
                    if(Long.bitCount(t.selected)==2)action="Подтвердить снос";
                    else{
                        long available=t.model.optLong("own")&~t.selected;
                        assertTrue("No remaining discard candidate",available!=0);
                        clickCurrentCard(t,Long.numberOfTrailingZeros(available));return;
                    }
                }else if(t.phase()==3){
                    // The declared contract must be legal after the actual auction.
                    int bid=t.model.optInt("bid",-1);
                    assertTrue("Minimum declaration not legal",t.allowed(bid));
                    declaration[0]=t.bidName(bid);declareNow[0]=true;action="Заказать контракт";
                }else if(t.phase()==0)action="Пас";
                else if(t.phase()==4)action=t.allowed(1)?"Вист":"Пас на висте";
                else if(t.playing()){
                    playingNow[0]=true;long legal=t.model.optLong("legal");
                    assertTrue("Human turn without a legal card",legal!=0);
                    clickCurrentCard(t,Long.numberOfTrailingZeros(legal));return;
                }
                if(action!=null){
                    Button b=findCell(t.actions,action);
                    assertNotNull("Expected current action: "+action,b);
                    assertTrue("Action not visible/enabled: "+action,b.isShown()&&b.isEnabled());
                    int oldPhase=t.phase(),oldAuction=t.auction.size(),oldDefence=t.defence.size();
                    long oldDiscard=t.discard;
                    assertTrue("Action listener missing: "+action,b.performClick());
                    if(!declareNow[0])assertTrue("Action did not advance state: "+action,
                        t.phase()!=oldPhase||t.auction.size()!=oldAuction||t.defence.size()!=oldDefence||t.discard!=oldDiscard);
                }
            });
            if(settledNow[0])break;
            if(declareNow[0])selectContract(declaration[0]);
            if(playingNow[0]&&!gameplayProof){proof(c,"06-competitive-table");gameplayProof=true;}
            Thread.sleep(100);
        }
        device.waitForIdle();
        boolean settled=device.hasObject(By.text("Следующая раздача"));
        if(!settled)proof(c,"failure-competitive");
        assertTrue("Competitive round must settle: "+tableState(),settled);
        proof(c,"07-competitive-settlement");observedToolbar("settled-score","Пуля · гора · висты",ToolbarDestination.SCORE);proof(c,"08-score-sheet");closeDialog();
        JSONObject before=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
        assertTrue(before.getBoolean("recorded"));assertEquals(1,before.getJSONArray("rounds").length());
        // Navigate by the activity's actual menu action rather than an
        // emulator back key that can be consumed by transient system bars.
        text("‹ Меню").click();text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Следующая раздача");
        JSONObject after=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
        for(String k:new String[]{"seed","path","pool","mountain","whists","rounds","recorded"})assertEquals(before.get(k).toString(),after.get(k).toString());
        proof(c,"09-restored-settlement");
    }
    // Use current, fully laid-out control geometry on the UI thread;
    // a stale UiObject2 must not mask replay logic or layout failures.
    private void touchReplayControl(Button button,String description) throws Exception {
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        final Rect bounds=new Rect();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            assertSame("wrong current replay action",button,description.equals("Назад")?activeTable().backButton:activeTable().nextButton);
            assertEquals(description,button.getContentDescription().toString());
            assertTrue(button.isEnabled());assertTrue(button.isShown());assertTrue(button.isAttachedToWindow());
            assertTrue("replay action not visible",button.getGlobalVisibleRect(bounds));
            assertEquals(button.getWidth(),bounds.width());assertEquals(button.getHeight(),bounds.height());
            assertTrue(bounds.width()>0&&bounds.height()>0);
        });
        // Use screen coordinates, matching real UiDevice touch events.
        final int[] point=new int[2];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            button.getLocationOnScreen(point);point[0]+=button.getWidth()/2;point[1]+=button.getHeight()/2;
        });
        assertTrue(device.click(point[0],point[1]));device.waitForIdle();
    }

    private void selectDiscardCard(String label,int count) throws Exception {
        DeviceChecks.tappable(device,By.pkg(PKG).desc(label)).click();
        new MigrationSessionTest().await("Discard selection did not advance to "+count,10000,()->{
            TableActivity t=resumedTableOrNull();
            if(t==null||!t.selecting()||t.hand.isLayoutRequested()||Long.bitCount(t.selected)!=count)return false;
            for(int i=0;i<32;i++)if((t.selected&(1L<<i))!=0&&label.equals(t.cardName(i)))return true;
            return false;
        });
    }

    @Test public void actualDealFromTalonThroughSettlement() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол");assertTrue("Both packaged tablebases must load",LabApplication.awaitEndgames(60));
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");dismissFullscreenEducation();device.waitForIdle();
        assertTalonPresentation(false);proof(c,"00-talon-hidden");
        text("Выбрать контракт").click();assertInitialContractLayout();
        proof(c,"01-contract-grid");
        // All 25 ordinary contracts have explicit suit/level controls.
        android.graphics.Rect reference=contractCell("6 ♠");
        for(String suit:new String[]{"♠","♣","♦","♥","БК"}){
            android.graphics.Rect r=contractCell("6 "+suit);
            assertEquals(reference.width(),r.width());assertEquals(reference.height(),r.height());
        }
        // Scroll if the landscape dialog cannot display the entire grid.
        android.graphics.Rect mr=contractCell("Мизер");
        assertEquals(reference.width(),mr.width());assertEquals(reference.height(),mr.height());
        selectContract("7 ♦");
        assertTrue("Contract dialog did not close",device.wait(Until.gone(By.res(PKG,"contract_scroll")),10000));
        text("Подтвердить снос");device.waitForIdle();
        assertTalonPresentation(true);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            assertEquals("Selected contract", "7 ♦", t.contract());
            assertTrue("Expected discard phase",t.selecting());
            assertTrue("Contract heading not shown",t.heading.isShown());
            assertTrue("Wrong heading: "+t.heading.getText(),t.heading.getText().toString().contains(" · 7 ♦  ·  "));
        });
        assertTrue("Contract missing from displayed heading",device.wait(Until.hasObject(By.textContains(" · 7 ♦  ·  ")),10000));
        proof(c,"02-diamond-contract");
        device.pressBack();
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);
        text("Выбрать контракт").click();
        selectContract("Мизер");
        assertTrue("Misere dialog did not close",device.wait(Until.gone(By.res(PKG,"contract_scroll")),10000));
        text("Подтвердить снос");
        Pattern p=Pattern.compile("(Т|К|Д|В|10|9|8|7)[♠♥♦♣]");
        List<String> cards=new ArrayList<>();
        DeviceChecks.await("Expected two selectable cards",()->{
            cards.clear();
            for(UiObject2 card:device.findObjects(By.pkg(PKG).desc(p))){
                if(DeviceChecks.visible(card)&&card.isEnabled()&&card.isClickable()){
                    String label=card.getContentDescription();
                    if(label!=null&&!cards.contains(label))cards.add(label);
                    if(cards.size()==2)return true;
                }
            }
            return false;
        });
        selectDiscardCard(cards.get(0),1);
        selectDiscardCard(cards.get(1),2);
        DeviceChecks.tappable(device,By.pkg(PKG).text("Подтвердить снос")).click();
        proof(c,"03-table");
        toolbar("Назад");toolbar("Вперёд");text("Авто");
        // Exercise the real asynchronous engine path, not only dialog navigation.
        observedToolbar("deal-computed-hint","Подсказка",ToolbarDestination.HINT,()->{
        assertTrue("Hint result never reached dialog",device.wait(Until.hasObject(By.pkg(PKG).textStartsWith("Рекомендуемый ход")),90000));
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.usedHint);assertFalse(t.busy);
            assertTrue("Hint changed played cards",t.path.isEmpty());
            assertEquals(View.GONE,t.side.getVisibility());
            assertNotNull(t.hintDetail);assertTrue(t.hintDetail.getText().toString().contains("Рекомендуемый ход"));
        });
        });
        proof(c,"13-computed-hint");closeDialog();text("Авто").click();
        assertTrue("Round must finish",device.wait(Until.hasObject(By.text("Следующая раздача")),180000));
        assertTrue(device.hasObject(By.textStartsWith("Контракт сыгран"))||device.hasObject(By.textStartsWith("Контракт не сыгран")));
        proof(c,"04-settlement");text("История ходов").click();closeDialog();
        final ArrayList<Integer> completed=new ArrayList<>();
        final Button[] replayControls=new Button[2];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse("Autoplay remained active after completion",t.auto);
            completed.addAll(t.path);assertEquals(30,completed.size());
            replayControls[0]=t.backButton;replayControls[1]=t.nextButton;
            t.render();
            assertSame("back recreated on equivalent render",replayControls[0],t.backButton);
            assertSame("forward recreated on equivalent render",replayControls[1],t.nextButton);
        });
        touchReplayControl(replayControls[0],"Назад");
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(completed.subList(0,29),t.path);
            assertFalse(t.done());assertTrue(t.paused);assertTrue(t.nextButton.isEnabled());
            assertSame("back replaced on rewind",replayControls[0],t.backButton);
            assertSame("forward replaced on rewind",replayControls[1],t.nextButton);
            t.render();
            assertSame(replayControls[1],t.nextButton);
        });
        touchReplayControl(replayControls[1],"Вперёд");
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(completed,t.path);assertTrue(t.done());assertFalse(t.auto);
            assertNotNull(t.review.distribution);assertReviewGeometry(t);
            assertPlayedExport(t);
        });
        // Deterministic stress on the actual recorded path: every ply, three
        // complete rewind/replay cycles. No stochastic solver work or sleeps.
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();String[] states=new String[31];
            states[30]=t.model.toString();
            for(int i=29;i>=0;i--){
                assertTrue(t.backButton.isEnabled());assertTrue(t.backButton.performClick());
                assertEquals(completed.subList(0,i),t.path);states[i]=t.model.toString();
            }
            for(int cycle=0;cycle<3;cycle++){
                for(int i=1;i<=30;i++){
                    assertTrue(t.nextButton.isEnabled());assertTrue(t.nextButton.performClick());
                    assertEquals(completed.subList(0,i),t.path);assertEquals("forward state "+i,states[i],t.model.toString());
                }
                for(int i=29;i>=0;i--){
                    assertTrue(t.backButton.isEnabled());assertTrue(t.backButton.performClick());
                    assertEquals(completed.subList(0,i),t.path);assertEquals("back state "+i,states[i],t.model.toString());
                }
            }
            // Add two alternative opening branches without letting autoplay
            // schedule extra work. Verify every recorded alternative by replay.
            long other=t.model.optLong("legal")&~(1L<<completed.get(0));
            assertTrue(Long.bitCount(other)>=2);
            LinkedHashMap<Integer,String> variants=new LinkedHashMap<>();
            variants.put(completed.get(0),states[1]);
            for(int j=0;j<2;j++){
                int card=Long.numberOfTrailingZeros(other);other&=other-1;
                t.append(card);variants.put(card,t.model.toString());t.rewind();
                assertEquals(states[0],t.model.toString());
            }
            assertEquals(variants.keySet(),t.branches.get("[]"));
            for(Map.Entry<Integer,String> v:variants.entrySet()){
                t.replayCard(v.getKey());assertEquals(v.getValue(),t.model.toString());t.rewind();
            }
            assertEquals(states[0],t.model.toString());
        });
        // Android has to perform an actual layout pass before a touch on
        // the restored opening. Do not waive visibility assertions.
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            assertEquals(0,t.path.size());assertEquals(0,t.next());assertTrue(t.paused);
            long legal=t.model.optLong("legal")&~(1L<<completed.get(0));
            assertTrue("Opening must have a different legal card",legal!=0);
            clickCurrentCard(t,Long.numberOfTrailingZeros(legal));
            assertFalse("Alternative card left game paused",t.paused);
            assertEquals(1,t.path.size());
            assertNotEquals(completed.get(0),t.path.get(0));
        });
        long until=android.os.SystemClock.elapsedRealtime()+90000;
        boolean advanced=false;
        while(android.os.SystemClock.elapsedRealtime()<until){
            final boolean[] moved={false};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->moved[0]=activeTable().path.size()>1);
            if(moved[0]){advanced=true;break;}Thread.sleep(100);
        }
        assertTrue("Opponent did not respond after replay branch",advanced);
        proof(c,"16-replayed-alternative");
    }

    private void assertLandscapeHandFixture(TableActivity t){
        assertFalse("Landscape-only hand test entered portrait layout",t.portraitLayout);
        assertEquals(android.content.res.Configuration.ORIENTATION_LANDSCAPE,t.getResources().getConfiguration().orientation);
        assertTrue("Landscape-only hand test has non-landscape window: "+t.tableRoot.getWidth()+"x"+t.tableRoot.getHeight(),
            t.tableRoot.getWidth()>t.tableRoot.getHeight()&&t.tableRoot.getHeight()>0);
    }
    @Test public void diamondSevenAndHandLayout() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putBoolean("grouped",true).putInt("rankMode",1).putString("suits","2013").commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
        // Reproduce the actual failing predecessor orientation explicitly,
        // independent of JUnit method execution order.
        launchHome(launch,false);
        orientHome(true);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        // Find an actual deterministic deal with 7 diamonds and at least
        // one other diamond; no fabricated model and no hidden info in UI.
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertLandscapeHandFixture(t);boolean found=false;
            for(long seed=20261202;seed<20261458;seed++){
                try{
                    JSONObject m=new JSONObject(TableActivity.state(seed,123,0,-1,0,new int[0],8,true,0));
                    long own=m.optLong("own");
                    if((own&(1L<<23))!=0&&Long.bitCount(own&0xff0000L)>=2){
                        t.seed=seed;t.analysis=123;t.leader=0;t.load();found=true;break;
                    }
                }catch(Exception e){throw new AssertionError(e);}
            }
            assertTrue("fixture deal not found",found);
        });
        for(boolean pinned:new boolean[]{false,true}){
            for(int rank:new int[]{0,1,2}){
                final int mode=rank;
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();t.rankMode=mode;t.applyPanelPreference(pinned);t.render();
                });
                InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertLandscapeHandFixture(t);assertFalse("hand still requesting layout",t.hand.isLayoutRequested());
                    long own=t.model.optLong("own");assertEquals(Long.bitCount(own),t.hand.getChildCount());
                    int prev=-1,previousRank=-1,previousRight=-1,firstTop=-1;
                    Map<Integer,View> identities=new HashMap<>();
                    for(int i=0;i<t.hand.getChildCount();i++){
                        View v=t.hand.getChildAt(i);int id=((TableActivity.CardButton)v).card;
                        int suit=id/8,idx=suit==2?0:suit==0?1:suit==1?2:3;
                        assertTrue("suit interleaving",idx>=prev);
                        if(idx==prev&&mode<2)assertTrue("rank order",mode==0?id%8>=previousRank:id%8<=previousRank);
                        prev=idx;previousRank=id%8;
                        Rect r=new Rect();assertTrue("card not visible: "+id,v.getGlobalVisibleRect(r));
                        assertTrue("zero card width",v.getWidth()>0);
                        assertEquals(v.getWidth(),r.width());assertEquals(v.getHeight(),r.height());
                        if(i==0)firstTop=r.top;
                        assertEquals("Landscape card row changed at "+id,firstTop,r.top);
                        assertTrue("card overlap: card="+id+" bounds="+r+" previousRight="+previousRight,r.left>=previousRight);previousRight=r.right;
                        assertEquals(t.cardName(id),v.getContentDescription().toString());identities.put(id,v);
                    }
                    View seven=t.hand.findViewWithTag("card-23");assertNotNull(seven);assertEquals("7♦",seven.getContentDescription().toString());
                    if(mode==1)assertSame("seven must begin diamond group",seven,t.hand.getChildAt(0));
                    t.render();
                    for(Map.Entry<Integer,View> e:identities.entrySet())assertSame("unnecessary card replacement",e.getValue(),t.hand.findViewWithTag("card-"+e.getKey()));
                });
            }
        }
        proof(c,"17-seven-diamonds-pinned");
        // Exercise the real 12-card discard phase under pinned layout and
        // touch the named seven (not whichever card happens to be first).
        text("Выбрать контракт").click();selectContract("7 ♦");
        text("Подтвердить снос");device.waitForIdle();
        final int[] point=new int[2];final View[] identity=new View[1];final Button[] confirmIdentity=new Button[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertLandscapeHandFixture(t);assertTrue(t.selecting());assertEquals(12,t.hand.getChildCount());
            confirmIdentity[0]=(Button)t.actions.findViewWithTag("action-confirm_discard");
            assertNotNull(confirmIdentity[0]);assertFalse(confirmIdentity[0].isEnabled());
            t.render();assertSame(confirmIdentity[0],t.actions.findViewWithTag("action-confirm_discard"));
            int priorRight=-1,firstTop=-1;
            for(int i=0;i<12;i++){
                View v=t.hand.getChildAt(i);Rect r=new Rect();
                assertTrue("12-card hand outside viewport",v.getGlobalVisibleRect(r));
                assertEquals(v.getWidth(),r.width());assertEquals(v.getHeight(),r.height());
                if(i==0)firstTop=r.top;
                assertEquals("12-card landscape row changed",firstTop,r.top);
                assertTrue("12-card overlap at "+i+": "+r,r.left>=priorRight);
                priorRight=r.right;
            }
            View seven=t.hand.findViewWithTag("card-23");assertNotNull(seven);assertTrue(seven.isEnabled());identity[0]=seven;
            seven.getLocationOnScreen(point);point[0]+=seven.getWidth()/2;point[1]+=seven.getHeight()/2;
        });
        assertTrue(device.click(point[0],point[1]));device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals("exact card selected",1L<<23,t.selected);
            assertSame(identity[0],t.hand.findViewWithTag("card-23"));assertTrue(identity[0].isSelected());
            assertSame(confirmIdentity[0],t.actions.findViewWithTag("action-confirm_discard"));assertFalse(confirmIdentity[0].isEnabled());
        });
        assertTrue(device.click(point[0],point[1]));device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals("exact card deselected",0L,t.selected);
            assertSame(identity[0],t.hand.findViewWithTag("card-23"));
        });
        proof(c,"18-twelve-card-discard-pinned");
    }
    private void rotateTable(boolean portrait,TableActivity identity) throws Exception {
        if(portrait)device.setOrientationNatural();else device.setOrientationLeft();
        long until=android.os.SystemClock.elapsedRealtime()+15000;
        boolean ready=false;
        while(android.os.SystemClock.elapsedRealtime()<until){
            final boolean[] matched={false};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertSame("rotation recreated the live table",identity,t);
                matched[0]=t.portraitLayout==portrait&&!t.tableRoot.isLayoutRequested()&&
                    (portrait?t.tableRoot.getHeight()>t.tableRoot.getWidth():t.tableRoot.getWidth()>t.tableRoot.getHeight());
            });
            if(matched[0]){ready=true;break;}Thread.sleep(50);
        }
        assertTrue("orientation/layout not applied",ready);
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
    }
    private void assertResponsiveTable(TableActivity t,boolean portrait){
        assertEquals(portrait,t.portraitLayout);
        assertTrue(t.board.getWidth()>0&&t.board.getHeight()>=t.dp(100));
        assertEquals(TableHeader.stackedFor(t.getResources().getConfiguration()),t.tableHeader.stacked);
        assertToolbarFits(t);
        assertPositionDrawing(t);
        ArrayList<Rect> bounds=new ArrayList<>();ArrayList<Integer> ids=new ArrayList<>();
        for(int i=0;i<t.hand.getChildCount();i++){
            View v=t.hand.getChildAt(i);Rect r=new Rect();assertTrue(v.getGlobalVisibleRect(r));
            assertEquals(v.getWidth(),r.width());assertEquals(v.getHeight(),r.height());
            assertTrue("card too narrow",v.getWidth()>=t.dp(portrait?32:20));
            for(Rect prev:bounds)assertFalse("cards overlap",Rect.intersects(prev,r));
            bounds.add(r);ids.add(((TableActivity.CardButton)v).card);
        }
        assertEquals(t.sorted(t.model.optLong("own"),t.model.optJSONArray("order")),ids);
        if(portrait&&ids.size()==12)assertTrue("12 card hand must wrap",bounds.get(0).top<bounds.get(11).top);
        if(!portrait&&ids.size()>1)assertEquals(bounds.get(0).top,bounds.get(bounds.size()-1).top);
        if(t.pinAnalysis){
            Rect panel=new Rect();assertTrue(t.side.getGlobalVisibleRect(panel));
            assertEquals(t.side.getWidth(),panel.width());assertEquals(t.side.getHeight(),panel.height());
        }
    }
    @Test public void responsiveRotationPreservesPosition() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        final TableActivity[] activity=new TableActivity[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();activity[0]=t;t.seed=2026120603L;t.analysis=123;t.leader=0;t.load();
        });
        text("Выбрать контракт").click();selectContract("7 ♦");text("Подтвердить снос");
        final String[] state=new String[1];final long[] selection=new long[1];final Map<Integer,View> views=new HashMap<>();
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.selecting());assertEquals(12,t.hand.getChildCount());
            int card=((TableActivity.CardButton)t.hand.getChildAt(0)).card;clickCurrentCard(t,card);
            selection[0]=t.selected;state[0]=tableStateOnMain(t);t.applyPanelPreference(true);
            for(int i=0;i<t.hand.getChildCount();i++){View v=t.hand.getChildAt(i);views.put(((TableActivity.CardButton)v).card,v);}
        });
        for(boolean portrait:new boolean[]{true,false,true}){
            rotateTable(portrait,activity[0]);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(state[0],tableStateOnMain(t));assertEquals(selection[0],t.selected);
                assertResponsiveTable(t,portrait);
                for(Map.Entry<Integer,View> v:views.entrySet())assertSame(v.getValue(),t.hand.findViewWithTag("card-"+v.getKey()));
            });
            proof(c,portrait?"21-portrait-discard-pinned":"22-landscape-discard-pinned");
        }
        // Select the second card by actual touch in the portrait second row.
        final int[] point=new int[2];final int[] card=new int[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();View v=t.hand.getChildAt(11);card[0]=((TableActivity.CardButton)v).card;
            v.getLocationOnScreen(point);point[0]+=v.getWidth()/2;point[1]+=v.getHeight()/2;
        });
        assertTrue(device.click(point[0],point[1]));device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(selection[0]|(1L<<card[0]),t.selected);
        });
        text("Подтвердить снос").click();
        long until=android.os.SystemClock.elapsedRealtime()+90000;
        boolean advised=false;
        while(android.os.SystemClock.elapsedRealtime()<until){
            final boolean[] ok={false};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->ok[0]=activeTable().currentAdvice()&&!activeTable().busy);
            if(ok[0]){advised=true;break;}Thread.sleep(100);
        }
        assertTrue("pinned advice not computed",advised);
        final String[] key=new String[1],advice=new String[1];final int[] recommendation=new int[1],epoch=new int[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.humanDecision());key[0]=t.decisionKey();advice[0]=t.adviceText;recommendation[0]=t.adviceCard;epoch[0]=t.epoch;
        });
        rotateTable(false,activity[0]);rotateTable(true,activity[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(key[0],t.decisionKey());assertEquals(epoch[0],t.epoch);
            assertTrue(t.currentAdvice());assertEquals(advice[0],t.adviceText);assertEquals(recommendation[0],t.adviceCard);
            assertResponsiveTable(t,true);
            // Create a played prefix in a paused replay context; no timer or
            // hidden allocation changes are involved.
            t.paused=true;t.append(recommendation[0]);state[0]=tableStateOnMain(t);assertEquals(1,t.path.size());
        });
        rotateTable(false,activity[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(state[0],tableStateOnMain(t));assertTrue(t.paused);
            t.rewind();assertTrue(t.currentAdvice());assertEquals(key[0],t.decisionKey());assertEquals(recommendation[0],t.adviceCard);
            state[0]=tableStateOnMain(t);
        });
        rotateTable(true,activity[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(state[0],tableStateOnMain(t));assertTrue(t.paused);
            assertTrue(t.currentAdvice());assertTrue(t.nextButton.isEnabled());assertTrue(t.nextButton.performClick());
            assertEquals(Arrays.asList(recommendation[0]),t.path);
            assertFalse(t.currentAdvice());assertResponsiveTable(t,true);
        });
        proof(c,"23-portrait-replay");
    }

    private List<Integer> independentHandOrder(TableActivity t) throws Exception {
        long mask=t.model.optLong("own");
        JSONArray source=t.model.optJSONArray("order");
        List<Integer> dealt=new ArrayList<>();
        if(source!=null)for(int i=0;i<source.length();i++){
            int card=source.getInt(i);
            if(card>=0&&card<32&&(mask&(1L<<card))!=0&&!dealt.contains(card))dealt.add(card);
        }
        for(int card=0;card<32;card++)if((mask&(1L<<card))!=0&&!dealt.contains(card))dealt.add(card);
        List<Integer> out=new ArrayList<>();
        for(int g=0;g<(t.grouped?4:1);g++){
            int suit=t.grouped?t.order[g]:-1;
            if(t.rankMode==2){
                for(int card:dealt)if(suit<0||card/8==suit)out.add(card);
            }else for(int r=0;r<8;r++){
                int rank=t.rankMode==0?r:7-r;
                for(int card:dealt)if((suit<0||card/8==suit)&&card%8==rank)out.add(card);
            }
        }
        return out;
    }

    private void assertSelection(TableActivity t,long expected,Map<Integer,View> identities,String model){
        assertEquals("Selected mask",expected,t.selected);
        assertEquals("Selection modified native model",model,t.model.toString());
        assertEquals(identities.size(),t.hand.getChildCount());
        for(Map.Entry<Integer,View> e:identities.entrySet()){
            View v=t.hand.findViewWithTag("card-"+e.getKey());
            assertSame("Card identity changed: "+e.getKey(),e.getValue(),v);
            assertEquals("Selected appearance mismatch: "+e.getKey(),(expected&(1L<<e.getKey()))!=0,v.isSelected());
        }
        Button confirm=(Button)t.actions.findViewWithTag("action-confirm_discard");
        assertNotNull(confirm);assertEquals(Long.bitCount(expected)==2,confirm.isEnabled());
    }

    private void touchIdentity(TableActivity identity,int card,long expected) throws Exception {
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        final int[] point=new int[2];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertSame(identity,t);
            View v=t.hand.findViewWithTag("card-"+card);
            assertNotNull(v);assertTrue(v.isEnabled()&&v.isShown());
            Rect r=new Rect();assertTrue(v.getGlobalVisibleRect(r));
            assertEquals(v.getWidth(),r.width());assertEquals(v.getHeight(),r.height());
            v.getLocationOnScreen(point);point[0]+=v.getWidth()/2;point[1]+=v.getHeight()/2;
        });
        assertTrue(device.click(point[0],point[1]));device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertSame(identity,t);
            assertEquals("Actual touch selected wrong card: "+card,expected,t.selected);
        });
    }

    @Test public void allCardIdentitiesInBothOrientationsAndPanelStates() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        // Use actual public native 12-card holdings; greedily retain a small,
        // deterministic corpus covering every identity. Never forge model JSON.
        final List<Long> seeds=new ArrayList<>();
        long covered=0;
        for(long seed=2026120600L;seed<2026120856L&&covered!=0xffffffffL;seed++){
            JSONObject m=new JSONObject(TableActivity.state(seed,123,0,2,0,new int[0],8,true,0));
            long own=m.getLong("own");assertEquals(12,Long.bitCount(own));
            if((own&~covered)!=0){seeds.add(seed);covered|=own;}
        }
        assertEquals("Corpus must cover all 32 identities",0xffffffffL,covered);
        final TableActivity[] identity=new TableActivity[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->identity[0]=activeTable());
        long touched=0;
        int contexts=0;
        for(boolean portrait:new boolean[]{false,true}){
            if(portrait)rotateTable(true,identity[0]);
            for(boolean pinned:new boolean[]{false,true}){
                final int context=contexts++;
                long exercised=0;
                for(int index=0;index<seeds.size();index++){
                    final long seed=seeds.get(index);
                    final int trial=index;
                    final Map<Integer,View> identities=new LinkedHashMap<>();
                    final String[] model=new String[1];
                    final long[] mask={0};
                    InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                        TableActivity t=activeTable();assertSame(identity[0],t);assertEquals(portrait,t.portraitLayout);
                        t.seed=seed;t.analysis=123;t.leader=0;t.mode=2;t.level=7;
                        t.discard=0;t.selected=0;t.path.clear();t.branches.clear();
                        t.grouped=(context+trial)%2==0;t.rankMode=(context+trial)%3;
                        for(int i=0;i<4;i++)t.order[i]=(i+context+trial)%4;
                        t.applyPanelPreference(pinned);t.load();
                        assertTrue(t.selecting());assertFalse(t.busy);
                    });
                    InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
                    InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                        TableActivity t=activeTable();assertResponsiveTable(t,portrait);assertEquals(pinned,t.pinAnalysis);
                        assertEquals(pinned?View.VISIBLE:View.GONE,t.side.getVisibility());
                        assertEquals(12,t.hand.getChildCount());
                        List<Integer> actual=new ArrayList<>();
                        String[] ranks={"Т","К","Д","В","10","9","8","7"};
                        String[] suits={"♠","♥","♦","♣"};
                        for(int i=0;i<t.hand.getChildCount();i++){
                            View v=t.hand.getChildAt(i);int card=((TableActivity.CardButton)v).card;
                            assertNull("Duplicate view identity",identities.put(card,v));
                            assertEquals(ranks[card%8]+suits[card/8],v.getContentDescription().toString());
                            actual.add(card);
                            mask[0]|=1L<<card;
                        }
                        assertEquals(t.model.optLong("own"),mask[0]);
                        try{assertEquals(independentHandOrder(t),actual);}catch(Exception e){throw new AssertionError(e);}
                        model[0]=t.model.toString();
                        for(Map.Entry<Integer,View> e:identities.entrySet()){
                            int card=e.getKey();View v=e.getValue();
                            assertTrue(v.isEnabled());assertTrue(v.performClick());
                            assertSelection(t,1L<<card,identities,model[0]);
                            assertTrue(v.performClick());assertSelection(t,0,identities,model[0]);
                        }
                        // A third choice must not displace either selected
                        // card. Deselecting one then permits the next choice.
                        List<Integer> ids=new ArrayList<>(identities.keySet());
                        int a=ids.get(0),b=ids.get(1),d=ids.get(2);
                        identities.get(a).performClick();identities.get(b).performClick();
                        assertSelection(t,(1L<<a)|(1L<<b),identities,model[0]);
                        identities.get(d).performClick();
                        assertSelection(t,(1L<<a)|(1L<<b),identities,model[0]);
                        identities.get(a).performClick();identities.get(d).performClick();
                        assertSelection(t,(1L<<b)|(1L<<d),identities,model[0]);
                        identities.get(b).performClick();identities.get(d).performClick();
                        assertSelection(t,0,identities,model[0]);
                    });
                    exercised|=mask[0];
                    // Every ID receives real coordinate-based select and
                    // deselect events once, distributed across four contexts.
                    long touchHere=mask[0]&~touched;
                    while(touchHere!=0){
                        int card=Long.numberOfTrailingZeros(touchHere);touchHere&=touchHere-1;
                        if(card%4!=context)continue;
                        touchIdentity(identity[0],card,1L<<card);touchIdentity(identity[0],card,0);
                        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->assertSelection(activeTable(),0,identities,model[0]));
                        touched|=1L<<card;
                    }
                }
                assertEquals("Missing identity in orientation/pin context "+context,0xffffffffL,exercised);
                proof(c,"25-all-cards-context-"+context);
            }
        }
        assertEquals(4,contexts);assertEquals("Missing actual touch coverage",0xffffffffL,touched);
        android.util.Log.i("PreferansLab","Card matrix verified: "+seeds.size()+" real deals, 128 identity/context pairs, 64 coordinate touches");
    }

    private static final class RotationDecision {
        TableActivity.DecisionTrace trace;
        String key,model;
        int epoch;
        long legal,statsBefore;
    }

    private RotationDecision beginRotationDecision(TableActivity identity,long seed,int action,int samples) throws Exception {
        RotationDecision request=new RotationDecision();
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        request.statsBefore=c.getSharedPreferences("cardplay_stats_v1",0).getLong("training/closed/analyses",0);
        // Keep shared preferences consistent with onResume so an unrelated
        // settings reload cannot change the analysis budget of this fixture.
        c.getSharedPreferences("table",0).edit().putInt("samples",samples).putBoolean("pin_analysis",action==1).commit();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertSame(identity,t);assertFalse(t.busy);
            t.applyPanelPreference(false);
            t.seed=seed;t.analysis=seed+123;t.leader=0;t.mode=5;t.level=6;
            t.open=false;t.samples=samples;t.paused=true;t.auto=false;t.hold=false;
            t.discard=0;t.selected=0;t.path.clear();t.branches.clear();
            t.load();assertTrue(t.selecting());assertEquals(12,Long.bitCount(t.model.optLong("own")));
            long own=t.model.optLong("own");
            long first=Long.lowestOneBit(own);
            t.discard=first|Long.lowestOneBit(own^first);t.load();
            assertTrue(t.humanDecision());assertEquals(10,Long.bitCount(t.model.optLong("legal")));
            assertFalse(t.model.optBoolean("exposed"));assertFalse(t.currentAdvice());
            request.key=t.decisionKey();request.model=t.model.toString();request.epoch=t.epoch;
            request.legal=t.model.optLong("legal");
            long previous=t.decisionNumber;
            // Pinned advice invokes the normal schedule/compute path.
            // Action 2 is the real move worker in a paused one-step context,
            // so no second automatic move obscures the result.
            if(action==1)t.applyPanelPreference(true);else t.compute(2);
            assertTrue(t.busy);assertEquals(previous+1,t.decisionNumber);
            request.trace=t.lastDecision;assertEquals(action,request.trace.action);
        });
        return request;
    }

    private void awaitRotationDecision(TableActivity identity,RotationDecision request) throws Exception {
        long until=android.os.SystemClock.elapsedRealtime()+90000;
        boolean delivered=false;
        while(android.os.SystemClock.elapsedRealtime()<until){
            final boolean[] done={false};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertSame(identity,t);
                assertSame("Rotation submitted another worker request",request.trace,t.lastDecision);
                assertEquals(request.trace.number,t.decisionNumber);
                assertEquals("Rotation invalidated decision epoch",request.epoch,t.epoch);
                done[0]=request.trace.callbacks>0&&!t.busy;
            });
            if(done[0]){delivered=true;break;}Thread.sleep(25);
        }
        assertTrue("Original decision did not complete",delivered);
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertSame(identity,t);assertSame(request.trace,t.lastDecision);
            assertEquals(1,request.trace.callbacks);assertEquals(1,request.trace.accepted);
            assertTrue(request.trace.nativeStartedNanos>0);
            assertTrue(request.trace.nativeFinishedNanos>=request.trace.nativeStartedNanos);
            int card=request.trace.recommendation;
            assertTrue(card>=0&&card<32);assertTrue((request.legal&(1L<<card))!=0);
            assertEquals(request.epoch,t.epoch);
            if(request.trace.action==1){
                assertEquals(request.key,t.decisionKey());assertEquals(request.model,t.model.toString());
                assertTrue(t.currentAdvice());assertEquals(card,t.adviceCard);
                assertTrue(t.detail.getText().toString().startsWith("Рекомендуемый ход"));
                assertTrue(t.detail.getText().toString().contains(t.cardName(card)));
                assertTrue(t.path.isEmpty());
            }else{
                assertEquals("Worker move applied more than once or altered",Arrays.asList(card),t.path);
                assertFalse(t.currentAdvice());assertTrue(t.paused);
            }
            long stats=c.getSharedPreferences("cardplay_stats_v1",0).getLong("training/closed/analyses",0);
            assertEquals(request.statsBefore+(request.trace.action==1?1:0),stats);
        });
    }

    @Test public void calculationContinuesAcrossRotation() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        final TableActivity[] holder=new TableActivity[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->holder[0]=activeTable());
        TableActivity identity=holder[0];

        // Deterministic pending-request case. The gate is test-side only:
        // queue the genuine calculation behind a worker task, rotate twice
        // while it is outstanding, then release the worker in all outcomes.
        java.util.concurrent.CountDownLatch entered=new java.util.concurrent.CountDownLatch(1);
        java.util.concurrent.CountDownLatch release=new java.util.concurrent.CountDownLatch(1);
        java.util.concurrent.Future<?> gate=identity.worker.submit(()->{
            entered.countDown();
            try{if(!release.await(45,java.util.concurrent.TimeUnit.SECONDS))throw new AssertionError("Fixture gate timeout");}
            catch(InterruptedException e){Thread.currentThread().interrupt();throw new AssertionError(e);}
        });
        assertTrue("Worker fixture did not enter",entered.await(5,java.util.concurrent.TimeUnit.SECONDS));
        RotationDecision pending;
        try{
            pending=beginRotationDecision(identity,2026120711L,1,8);
            for(boolean portrait:new boolean[]{true,false}){
                rotateTable(portrait,identity);
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertSame(identity,t);
                    assertTrue("Pending request lost busy state",t.busy);
                    assertSame(pending.trace,t.lastDecision);assertEquals(pending.epoch,t.epoch);
                    assertEquals(pending.key,t.decisionKey());assertEquals(pending.model,t.model.toString());
                    assertEquals(0,pending.trace.nativeStartedNanos);assertEquals(0,pending.trace.callbacks);
                    assertResponsiveTable(t,portrait);
                });
            }
        }finally{release.countDown();}
        gate.get(5,java.util.concurrent.TimeUnit.SECONDS);
        awaitRotationDecision(identity,pending);
        proof(c,"26-pending-calculation-rotation");

        // Distinct real native requests, no artificial sleep in the native
        // call. Require an actual orientation configuration event between
        // JNI entry and return for each direction/action. Fast completions
        // still undergo exact-once checks but are not evidence of overlap.
        for(int action:new int[]{1,2}){
            boolean targetPortrait=action==1;
            boolean overlap=false;
            for(int trial=0;trial<3&&!overlap;trial++){
                rotateTable(!targetPortrait,identity);
                RotationDecision request=beginRotationDecision(identity,2026120800L+action*100L+trial,action,128);
                long until=android.os.SystemClock.elapsedRealtime()+5000;
                while(request.trace.nativeStartedNanos==0&&android.os.SystemClock.elapsedRealtime()<until)Thread.sleep(1);
                assertTrue("Native worker never entered JNI",request.trace.nativeStartedNanos>0);
                rotateTable(targetPortrait,identity);
                final long[] rotatedAt={0};
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertSame(identity,t);
                    assertSame(request.trace,t.lastDecision);assertEquals(request.epoch,t.epoch);
                    rotatedAt[0]=t.lastOrientationChangeNanos;
                });
                awaitRotationDecision(identity,request);
                overlap=request.trace.nativeStartedNanos<=rotatedAt[0]&&rotatedAt[0]<=request.trace.nativeFinishedNanos;
                android.util.Log.i("PreferansLab","Rotation exposure action="+action+" trial="+trial+
                    " nativeMs="+(request.trace.nativeFinishedNanos-request.trace.nativeStartedNanos)/1000000.0+
                    " rotationFromStartMs="+(rotatedAt[0]-request.trace.nativeStartedNanos)/1000000.0+" overlap="+overlap);
            }
            assertTrue("No observed JNI/configuration overlap for action="+action+"; timing coverage not established",overlap);
            proof(c,"27-native-overlap-action-"+action);
        }
    }

    private void waitPickup(TableActivity identity) throws Exception {
        long until=android.os.SystemClock.elapsedRealtime()+90000;
        boolean ready=false;
        while(android.os.SystemClock.elapsedRealtime()<until){
            final boolean[] matched={false};
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertSame(identity,t);matched[0]=t.pickup.ready();
                if(!matched[0])assertFalse("Pickup error: "+t.detail.getText(),t.detail.getText().toString().startsWith("Ошибка"));
            });
            if(matched[0]){ready=true;break;}Thread.sleep(50);
        }
        assertTrue("Pickup result not delivered",ready);
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
    }

    @Test public void pickupAdviceDiscardAndDeclaration() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        final TableActivity[] holder=new TableActivity[1];
        final long[] twelve={0},proposed={0},chosen={0},accepted={0};
        final String[] model={""};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();holder[0]=t;t.seed=2026120603L;t.analysis=123;t.leader=0;
            t.practiceAuction=true;t.auction.clear();t.auction.add(0);t.auction.add(-1);t.auction.add(-1);
            t.discard=t.selected=0;t.declared=-1;t.load();
            assertTrue(t.selecting());assertEquals(0,t.selected);assertEquals(0,t.discard);
            twelve[0]=t.model.optLong("own");assertEquals(12,Long.bitCount(twelve[0]));model[0]=t.model.toString();
        });
        observedToolbar("pickup-hint","Подсказка",ToolbarDestination.HINT,()->waitPickup(holder[0]));
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertNotNull(t.hintDialog);
            assertEquals(model[0],t.model.toString());assertEquals(0,t.selected);assertEquals(0,t.discard);
            assertEquals(2,Long.bitCount(t.pickup.recommended));assertEquals(t.pickup.recommended,t.pickup.highlight);
            assertTrue(t.pickup.recommendedBid>=0&&t.pickup.recommendedBid<=25&&t.pickup.recommendedBid!=15);
            assertTrue(t.hintDetail.getText().toString().contains("Начальная выборка 8"));
            assertTrue(t.hintDetail.getText().toString().contains("не денежная оптимизация"));
            proposed[0]=t.pickup.recommended;assertNotNull(t.pickup.dialogApply);assertTrue(t.pickup.dialogApply.isEnabled());
            // The apply action selects only; it does not confirm or declare.
            assertTrue(t.pickup.dialogApply.performClick());
            assertEquals(proposed[0],t.selected);assertEquals(0,t.discard);assertEquals(-1,t.declared);assertTrue(t.selecting());
            assertEquals(model[0],t.model.toString());
        });
        closeDialog();
        // Pin, select a genuinely different pair, and check the fixed-choice
        // evaluation rather than silently reverting to the recommended pair.
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();t.applyPanelPreference(true);
            long a=Long.lowestOneBit(twelve[0]&~proposed[0]);
            long b=Long.lowestOneBit(twelve[0]&~a);
            chosen[0]=a|b;assertNotEquals(proposed[0],chosen[0]);
            t.selected=chosen[0];t.render();
        });
        waitPickup(holder[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(chosen[0],t.pickup.recommended);assertEquals(chosen[0],t.selected);
            assertEquals(0,t.discard);assertEquals(-1,t.declared);assertEquals(model[0],t.model.toString());
            assertEquals(1,t.pickup.request().required==chosen[0]?1:0);
            accepted[0]=t.pickup.accepted;
        });
        rotateTable(true,holder[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.pickup.ready());assertEquals(chosen[0],t.pickup.recommended);
            assertEquals(accepted[0],t.pickup.accepted);assertEquals(model[0],t.model.toString());
        });
        proof(c,"29-pickup-selected-alternative");
        text("Подтвердить снос").click();text("Заказать контракт");waitPickup(holder[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(3,t.phase());assertEquals(chosen[0],t.discard);
            assertEquals(twelve[0]&~chosen[0],t.model.optLong("own"));assertEquals(-1,t.declared);
            assertEquals(chosen[0],t.pickup.recommended);assertTrue(t.allowed(t.pickup.recommendedBid));
            assertEquals(0,t.pickup.highlight);assertEquals(accepted[0],t.pickup.accepted);
            assertTrue(t.detail.getText().toString().contains("Подтверждённый снос"));
        });
        proof(c,"30-pickup-declaration");
    }

    private void assertReviewGeometry(TableActivity t){
        assertTrue(t.done());assertNotNull(t.review.distribution);
        assertEquals(View.VISIBLE,t.review.getVisibility());assertEquals(View.GONE,t.board.getVisibility());
        long seen=0;int cards=0;
        ArrayList<Rect> bounds=new ArrayList<>();
        for(String id:new String[]{"hand-1","hand-2","hand-0","two"}){
            android.widget.TextView label=t.review.body.findViewWithTag("review-label-"+id);
            DealReview.Strip strip=t.review.body.findViewWithTag("review-strip-"+id);
            assertNotNull(label);assertNotNull(strip);assertTextFits(label);
            if(id.startsWith("hand-"))assertTrue(label.getText().toString().endsWith("\n"+t.handPositionLabel(Integer.parseInt(id.substring(5)))));
            assertTrue("Heading overlaps cards: "+id,label.getBottom()<=strip.getTop());
            for(int i=0;i<strip.getChildCount();i++){
                DealReview.Face face=(DealReview.Face)strip.getChildAt(i);
                assertFalse(face.isClickable());assertTrue(face.getWidth()>0&&face.getHeight()>0);
                assertEquals(t.cardName(face.card),face.getContentDescription().toString());
                long bit=1L<<face.card;assertEquals(0,seen&bit);seen|=bit;cards++;
                Rect r=new Rect(0,0,face.getWidth(),face.getHeight());
                t.review.body.offsetDescendantRectToMyCoords(face,r);
                for(Rect prev:bounds)assertFalse("Review cards intersect",Rect.intersects(prev,r));
                bounds.add(r);
                for(String labelId:new String[]{"hand-1","hand-2","hand-0","two"}){
                    View heading=t.review.body.findViewWithTag("review-label-"+labelId);
                    Rect hr=new Rect(0,0,heading.getWidth(),heading.getHeight());
                    t.review.body.offsetDescendantRectToMyCoords(heading,hr);
                    assertFalse("Review label overlaps a card",Rect.intersects(hr,r));
                }
            }
        }
        assertEquals(32,cards);assertEquals(0xffffffffL,seen);
    }
    @Test public void completedReviewReadOnlyAndUnplayedPolicy() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch,false);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Сделать заявку");
        final TableActivity[] holder=new TableActivity[1];
        final String[] settled={""};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();holder[0]=t;t.seed=2026120603L;t.analysis=123;t.leader=0;
            t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));t.defence.clear();t.path.clear();t.declared=-1;t.discard=t.selected=0;t.load();
            long own=t.model.optLong("own");long first=Long.lowestOneBit(own);
            t.discard=first|Long.lowestOneBit(own&~first);t.declared=0;
            try{
                TableActivity.profileReview(t.seed,t.analysis,0,t.ints(t.auction),t.discard,0,new int[0],new int[0],0,0,new int[3],true);
                fail("Premature review exposed cards");
            }catch(IllegalArgumentException expected){}
            t.defence.addAll(Arrays.asList(0,0));t.load();assertTrue(t.done());assertTrue(t.model.optBoolean("unplayed"));
            assertNull(t.review.distribution);assertFalse(t.model.has("original"));
            assertFalse(t.shareText().contains(DealExport.SCHEMA));assertFalse(t.shareText().contains("originalHands"));
            assertRestrictedSharing(t);
            try{
                TableActivity.profileReview(t.seed,t.analysis,0,t.ints(t.auction),t.discard,0,t.ints(t.defence),new int[0],0,0,new int[3],false);
                fail("Disallowed unplayed review exposed cards");
            }catch(IllegalArgumentException expected){}
            settled[0]=c.getSharedPreferences(TableActivity.SESSION,0).getString("state",null);
            t.rewind();t.forward();t.replayCard(0);
            try{assertEquals(new JSONObject(settled[0]).toString(),t.snapshot().toString());}catch(JSONException e){throw new AssertionError(e);}
        });
        // Exercise the real settings checkbox and Save, not a change to the
        // frozen per-deal flag. Existing settled deal must remain concealed.
        observedToolbar("review-settings","Настройки",ToolbarDestination.SETTINGS);
        String revealLabel="Показывать расклад без виста (со следующей раздачи)";
        DeviceChecks.reveal(revealLabel,()->{
            TableActivity t=resumedTableOrNull();
            if(t==null||t.settingsDialog==null||!t.settingsDialog.isShowing())return null;
            View form=t.settingsDialog.findViewById(R.id.settings_scroll);
            return form==null?null:form.findViewById(R.id.settings_reveal_unplayed);
        });
        BySelector reveal=By.res(PKG,"settings_reveal_unplayed").text(revealLabel);
        UiObject2 checkbox=DeviceChecks.tappable(device,reveal);
        assertFalse("Expected concealed hands by default",checkbox.isChecked());
        DeviceChecks.tapFocused(device,revealLabel,()->settingsControl(R.id.settings_reveal_unplayed));
        DeviceChecks.await("Reveal did not become selected",()->{
            UiObject2 selected=device.findObject(reveal);
            return DeviceChecks.visible(selected)&&selected.isChecked();
        });
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            assertNotNull(t.settingsDialog);
            recordFontScale(t,"completedReviewReadOnlyAndUnplayedPolicy");
        });
        UiObject2 save=DeviceChecks.tappable(device,By.res("android","button1").pkg(PKG));
        assertTrue("Unexpected positive action","Сохранить".equalsIgnoreCase(save.getText()));
        DeviceChecks.tapFocused(device,"Сохранить",()->DeviceChecks.focusedDialogButton(android.R.id.button1,"Сохранить"));
        assertTrue("Settings stayed open",device.wait(Until.gone(By.res(PKG,"settings_scroll")),10000));
        DeviceChecks.await("Reveal save did not return to focused table",()->DeviceChecks.onMain(()->{
            TableActivity t=resumedTableOrNull();
            return t!=null&&t.settingsDialog==null&&DeviceChecks.readyWindow(t.getWindow().getDecorView());
        }));
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();
            assertTrue(c.getSharedPreferences("table",0).getBoolean("reveal_unplayed_0",false));
            assertFalse(t.revealUnplayed);assertNull(t.review.distribution);
            try{assertEquals(new JSONObject(settled[0]).toString(),t.snapshot().toString());}catch(JSONException e){throw new AssertionError(e);}
            t.fresh(true);assertTrue(t.revealUnplayed);
            // Real native second deal: second player passes, third passes
            // after human opening. Set fixture leader before dispatching.
            t.seed=2026120604L;t.analysis=124;t.leader=0;
            t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));t.defence.clear();t.path.clear();t.declared=-1;t.discard=t.selected=0;t.load();
            long own=t.model.optLong("own"),first=Long.lowestOneBit(own);
            t.logSimpleAdvice("fixture-test",0,"Recorded pre-declaration test observation");
            t.discard=first|Long.lowestOneBit(own&~first);t.declared=0;
            t.defence.addAll(Arrays.asList(0,0));t.load();assertTrue(t.done());assertNotNull(t.review.distribution);
            try{
                JSONObject fixture=DealExport.fixture(t);
                assertEquals(DealExport.SCHEMA,fixture.getString("schema"));
                assertEquals(BuildConfig.VERSION_NAME,fixture.getString("appVersion"));
                assertEquals("pickup-success-then-level-v2",fixture.getString("opponentContractPolicy"));
                assertEquals(3,fixture.getJSONArray("originalHands").length());
                assertEquals(3,fixture.getJSONArray("playingHands").length());
                assertEquals(2,fixture.getJSONArray("talonOrder").length());
                assertEquals(t.discard,fixture.getLong("discard"));
                assertEquals(0,fixture.getJSONArray("auction").getJSONObject(0).getInt("seat"));
                assertEquals(1,fixture.getJSONArray("defence").getJSONObject(0).getInt("seat"));
                assertEquals(2,fixture.getJSONArray("ledgerBefore").getJSONObject(0).getInt("pool"));
                assertEquals(4,fixture.getJSONArray("ledgerAfter").getJSONObject(0).getInt("pool"));
                assertEquals(1,fixture.getJSONArray("recommendations").length());
                assertFalse(fixture.has("seed"));assertCompleteSharing(t,fixture);
            }catch(JSONException e){throw new AssertionError(e);}
            assertFalse(t.model.has("original"));assertFalse(t.model.has("after"));
            settled[0]=c.getSharedPreferences(TableActivity.SESSION,0).getString("state",null);
            t.rewind();t.forward();t.replayCard(0);
            try{assertEquals(new JSONObject(settled[0]).toString(),t.snapshot().toString());}catch(JSONException e){throw new AssertionError(e);}
        });
        observedToolbar("review-share","Поделиться",ToolbarDestination.SHARE,()->{
            text("Запись раздачи");tapChoice("Поделиться раздачей","Диагностический отчёт",1);
            text("Текст с диагностикой");text("JSON-файл");
        });cancelDialog();
        for(boolean portrait:new boolean[]{true,false}){
            if(holder[0].portraitLayout!=portrait)rotateTable(portrait,holder[0]);
            for(boolean original:new boolean[]{false,true}){
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();t.review.original=original;t.review.build();
                });
                InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertReviewGeometry(t);
                    assertEquals(0,t.path.size());assertEquals(2,t.rounds.length());
                    assertEquals(4,t.pool[0]);assertEquals(0,t.mountain[0]);
                    try{assertEquals(new JSONObject(settled[0]).toString(),t.snapshot().toString());}catch(JSONException e){throw new AssertionError(e);}
                });
                proof(c,"31-review-"+portrait+"-"+original);
            }
        }
    }

    private void assertRestrictedSharing(TableActivity t){
        assertFalse(t.completeShareAllowed());
        try{
            String normal=t.shareText();
            assertEquals(normal,t.shareText(true));
            assertEquals(normal,t.shareIntent(TableActivity.SHARE_NORMAL).getStringExtra(Intent.EXTRA_TEXT));
            assertEquals(normal,t.shareIntent(TableActivity.SHARE_DIAGNOSTIC).getStringExtra(Intent.EXTRA_TEXT));
            assertFalse(normal.contains(DealExport.SCHEMA));assertFalse(normal.contains("originalHands"));
            try{t.shareIntent(TableActivity.SHARE_JSON);fail("Restricted JSON export permitted");}
            catch(IllegalStateException expected){}
        }catch(Exception e){throw new AssertionError(e);}
    }
    private void assertCompleteSharing(TableActivity t,JSONObject fixture){
        try{
            assertTrue(t.completeShareAllowed());
            String normal=t.shareText(),diagnostic=t.shareText(true);
            assertTrue(normal.contains("Исходный расклад:"));assertTrue(normal.contains("Взятки (0/1/2):"));
            assertFalse(normal.contains(DealExport.SCHEMA));assertFalse(normal.contains("Зафиксированные подсказки"));
            assertFalse(normal.contains(BuildConfig.SOURCE_REVISION));
            assertTrue(diagnostic.startsWith(normal));assertTrue(diagnostic.contains(fixture.toString()));
            Intent plain=t.shareIntent(TableActivity.SHARE_NORMAL),report=t.shareIntent(TableActivity.SHARE_DIAGNOSTIC);
            assertEquals("text/plain",plain.getType());assertEquals(normal,plain.getStringExtra(Intent.EXTRA_TEXT));
            assertEquals(diagnostic,report.getStringExtra(Intent.EXTRA_TEXT));
            Intent json=t.shareIntent(TableActivity.SHARE_JSON);
            assertEquals("application/json",json.getType());
            assertEquals(Intent.ACTION_SEND,json.getAction());
            android.net.Uri uri=json.getParcelableExtra(Intent.EXTRA_STREAM);
            assertNotNull(uri);assertEquals("content",uri.getScheme());
            assertEquals(t.getPackageName()+".dealexports",uri.getAuthority());
            assertEquals(uri,json.getClipData().getItemAt(0).getUri());
            assertTrue((json.getFlags()&Intent.FLAG_GRANT_READ_URI_PERMISSION)!=0);
            assertEquals(0,json.getFlags()&Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            try(java.io.InputStream in=t.getContentResolver().openInputStream(uri);
                java.util.Scanner reader=new java.util.Scanner(in,"UTF-8").useDelimiter("\\A")){
                assertEquals(fixture.toString(),reader.next());
            }
        }catch(Exception e){throw new AssertionError(e);}
    }
    private void assertPlayedExport(TableActivity t){
        try{
            JSONObject f=DealExport.fixture(t);
            JSONArray play=f.getJSONArray("play");
            assertEquals(30,play.length());
            long used=0;int lead=t.leader;
            JSONArray hands=f.getJSONArray("playingHands");
            for(int i=0;i<30;i++){
                JSONObject a=play.getJSONObject(i);
                int card=a.getInt("card"),seat=a.getInt("seat");
                assertEquals(t.path.get(i).intValue(),card);assertEquals(i/3+1,a.getInt("trick"));
                long bit=1L<<card;assertEquals(0,used&bit);used|=bit;
                assertTrue((hands.getLong(seat)&bit)!=0);
                if(i==0)assertEquals(lead,seat);
                if(i%3>0)assertEquals((play.getJSONObject(i-1).getInt("seat")+1)%3,seat);
            }
            assertEquals(30,Long.bitCount(used));
            assertEquals(0xffffffffL,used|(t.raspas()?f.getLong("talon"):f.getLong("discard")));
            assertCompleteSharing(t,f);
            assertFalse(f.has("seed"));
        }catch(JSONException e){throw new AssertionError(e);}
    }

    // Actual native replay validates every candidate prefix. Production
    // automatic execution only sees the public single-bit legal mask.
    static final class ForcedFixture {
        long seed,dead;int leadCard,forced;
    }
    ForcedFixture forcedFixture(boolean competitive)throws Exception{
        int[] empty={},auction={-1,0,-1},whist={1,0};
        for(long seed=2026120900L;seed<2026120964L;seed++){
            JSONObject prep=new JSONObject(TableActivity.state(seed,123,2,0,0,empty,1,false,0));
            long own=prep.getLong("own"),first=Long.lowestOneBit(own);
            long dead=first|Long.lowestOneBit(own&~first);
            for(int c=0;c<32;c++){
                if(((own&~dead)&(1L<<c))!=0)continue;
                JSONObject m;
                try{
                    m=new JSONObject(competitive?TableActivity.profileState(seed,123,2,auction,dead,0,whist,new int[]{c},1,false,0,0,0,new int[3]):
                        TableActivity.state(seed,123,2,0,dead,new int[]{c},1,false,0));
                }catch(IllegalArgumentException notLegal){continue;}
                long legal=m.optLong("legal");
                if(m.optInt("next")==0&&Long.bitCount(legal)==1&&Long.bitCount(m.optLong("own"))==10){
                    ForcedFixture f=new ForcedFixture();f.seed=seed;f.dead=dead;f.leadCard=c;f.forced=Long.numberOfTrailingZeros(legal);return f;
                }
            }
        }
        throw new AssertionError("No reachable forced-follow fixture");
    }
    void installForcedFixture(TableActivity t,ForcedFixture f){
        t.epoch++;t.handler.removeCallbacksAndMessages(null);t.busy=false;t.auto=false;t.paused=true;t.hold=false;
        t.seed=f.seed;t.analysis=123;t.leader=2;t.mode=0;t.level=6;t.open=false;
        t.auction.clear();t.defence.clear();t.path.clear();t.branches.clear();
        t.discard=f.dead;t.selected=0;t.declared=t.competitive?0:-1;
        if(t.competitive){t.auction.addAll(Arrays.asList(-1,0,-1));t.defence.addAll(Arrays.asList(1,0));}
        t.path.add(f.leadCard);t.usedHint=false;t.usedAuto=false;t.load();
        assertTrue(t.humanDecision());assertTrue(t.forcedHumanMove());
        assertEquals(10,Long.bitCount(t.model.optLong("own")));assertEquals(1L<<f.forced,t.model.optLong("legal"));
    }
    @Test public void manualForcedMoveExecution()throws Exception{
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        for(boolean competitive:new boolean[]{false,true}){
            if(competitive){observedToolbar("forced-game-choice","Игра",ToolbarDestination.GAME_CHOICE,()->{tapChoice("Конвенция","Сочи",0);text("Сделать заявку");});}
            ForcedFixture f=forcedFixture(competitive);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(competitive,t.competitive);assertTrue(t.autoForced);
                installForcedFixture(t,f);
                t.schedule();
            });
            Thread.sleep(650);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(1,t.path.size());
                t.paused=false;t.autoForced=false;t.schedule();
            });
            Thread.sleep(650);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(1,t.path.size());
                assertFalse(t.auto);assertFalse(t.usedHint);
                t.autoForced=true;t.schedule();
            });
            long deadline=android.os.SystemClock.elapsedRealtime()+5000;boolean advanced=false;
            while(android.os.SystemClock.elapsedRealtime()<deadline){
                final boolean[] moved={false};
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();
                    if(t.path.size()>=2){
                        assertEquals(f.forced,t.path.get(1).intValue());
                        assertFalse(t.auto);assertFalse(t.usedAuto);assertFalse(t.usedHint);
                        boolean logged=false;
                        for(int i=0;i<t.adviceLog.length();i++)if("automatic-forced".equals(t.adviceLog.optJSONObject(i).optString("kind")))logged=true;
                        assertTrue("Automatic forced action not logged",logged);moved[0]=true;
                        t.paused=true;t.epoch++;t.handler.removeCallbacksAndMessages(null);t.busy=false;
                    }
                });
                if(moved[0]){advanced=true;break;}Thread.sleep(30);
            }
            assertTrue("Manual mode did not execute mandatory move",advanced);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();t.epoch++;t.handler.removeCallbacksAndMessages(null);
                t.leader=0;t.path.clear();t.auction.clear();
                if(competitive)t.auction.addAll(Arrays.asList(0,-1,-1));
                t.paused=false;t.hold=false;t.load();
                assertEquals(10,Long.bitCount(t.model.optLong("legal")));assertFalse(t.auto);
            });
            Thread.sleep(650);
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(0,t.path.size());assertFalse(t.usedHint);
            });
        }
    }

    // A draw callback and a geometry record alone cannot prove visible ink.
    // Check both the independently rendered Board bitmap and the actual
    // composited display, in the reserved role-label rectangles.
    private void assertGoldInk(android.graphics.Bitmap bitmap,android.graphics.RectF bounds,String role){
        int left=(int)Math.floor(bounds.left),right=(int)Math.ceil(bounds.right);
        int top=(int)Math.floor(bounds.top),bottom=(int)Math.ceil(bounds.bottom);
        assertTrue("Role rectangle outside rendered image: "+role+" "+bounds,
            left>=0&&top>=0&&right<=bitmap.getWidth()&&bottom<=bitmap.getHeight()&&right>left&&bottom>top);
        boolean digit=false,word=false;
        int split=left+(right-left)/4;
        for(int y=top;y<bottom;y++)for(int x=left;x<right;x++){
            int color=bitmap.getPixel(x,y);
            // Allow rasterization/color-management differences, but exclude
            // the felt, panel, white card faces and muted text.
            if(Math.abs(android.graphics.Color.red(color)-217)<=16&&
               Math.abs(android.graphics.Color.green(color)-180)<=16&&
               Math.abs(android.graphics.Color.blue(color)-119)<=16){
                if(x<split)digit=true;else word=true;
            }
        }
        assertTrue("Missing visible gold role glyphs: "+role+" "+bounds,digit&&word);
    }
    private void assertDisplayedPositions(Context c,String evidenceName) throws InterruptedException{
        // Idle input queues do not guarantee that SurfaceFlinger has latched
        // the latest frame. Wait for a committed draw, then require actual
        // screenshot ink; never substitute the software Board bitmap.
        final android.graphics.RectF[] roles=new android.graphics.RectF[3];
        final String[] expected=new String[3];
        final java.util.concurrent.CountDownLatch frame=new java.util.concurrent.CountDownLatch(1);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue("Board not displayed",t.board.isShown());
            t.board.getViewTreeObserver().registerFrameCommitCallback(frame::countDown);
            t.board.invalidate();
        });
        assertTrue("No committed board frame",frame.await(10,java.util.concurrent.TimeUnit.SECONDS));
        InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue("Board not displayed",t.board.isShown());
            int[] location=new int[2];t.board.getLocationOnScreen(location);
            Rect visible=new Rect();assertTrue("Board is not visible",t.board.getGlobalVisibleRect(visible));
            for(int i=0;i<3;i++){
                expected[i]=((i-t.leader+3)%3+1)+"-я рука";
                assertEquals(expected[i],t.board.drawnPositions[i]);
                roles[i]=new android.graphics.RectF(t.board.positionBounds[i]);
                roles[i].offset(location[0],location[1]);
            }
        });
        // Use the very screenshot that is archived as evidence, not a second
        // capture that could show a different compositor frame.
        proof(c,evidenceName);
        android.graphics.Bitmap screen=android.graphics.BitmapFactory.decodeFile(
            new File(new File(c.getFilesDir(),"ui-proof"),evidenceName+".png").getAbsolutePath());
        assertNotNull("No composited display screenshot",screen);
        try{for(int i=0;i<3;i++)assertGoldInk(screen,roles[i],expected[i]);}
        finally{screen.recycle();}
    }
    private void assertPositionDrawing(TableActivity t){
        if(t.board.getVisibility()!=View.VISIBLE)return;
        int w=t.board.getWidth(),h=t.board.getHeight();
        assertTrue(w>0&&h>0);
        android.graphics.Bitmap image=android.graphics.Bitmap.createBitmap(w,h,android.graphics.Bitmap.Config.ARGB_8888);
        t.board.draw(new android.graphics.Canvas(image));
        for(int p=0;p<3;p++){
            String role=((p-t.leader+3)%3+1)+"-я рука";
            assertEquals(role,t.board.drawnPositions[p]);
            android.graphics.RectF name=t.board.nameBounds[p],pos=t.board.positionBounds[p];
            assertTrue("Position outside board",pos.left>=0&&pos.right<=w&&pos.top>=0&&pos.bottom<=h);
            assertTrue("Name outside board",name.left>=0&&name.right<=w&&name.top>=0&&name.bottom<=h);
            assertTrue("Name/position collision",name.bottom<=pos.top+1);
            assertGoldInk(image,pos,role);
            if(p!=0)assertTrue("Position overlaps opponent cards",pos.bottom<=t.board.opponentCardsTop(h));
            else assertTrue("Trick overlaps own label",t.board.trickBottom(h)<=name.top);
        }
        image.recycle();
        assertFalse(android.graphics.RectF.intersects(t.board.positionBounds[1],t.board.positionBounds[2]));
        assertTrue(t.board.getContentDescription().toString().contains(t.player(0)+" · "+t.handPositionLabel(0)));
    }
    private void assertSnapshotFields(JSONObject expected,JSONObject actual) throws JSONException{
        assertEquals(expected.length(),actual.length());
        for(Iterator<String> keys=expected.keys();keys.hasNext();){
            String key=keys.next();assertEquals("Restored field "+key,expected.get(key).toString(),actual.get(key).toString());
        }
    }
    private void verifyMidplayPolicyRestore(Context c,boolean modern)throws Exception{
        final String[] beforeModel={null};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();t.resetPool();t.paused=true;t.handler.removeCallbacksAndMessages(null);
            // Explicit migration fixture, separate from the live random-seat
            // and rotation checks. Seat 2 declares and leads; human follows.
            t.leader=2;t.modernBotPolicy=modern;
            t.auction.addAll(Arrays.asList(0,-1,-1));t.load();
            assertEquals(2,t.declarer());assertEquals(4,t.phase());assertEquals(0,t.next());
            t.defence.addAll(Arrays.asList(1,1));t.load();
            assertTrue(t.playing());assertEquals(2,t.next());
            try{
                int card=t.read(2).getInt("recommendation");
                assertTrue(card>=0&&card<32);t.append(card);
            }catch(Exception ex){throw new AssertionError(ex);}
            assertEquals(1,t.path.size());assertEquals(0,t.next());assertFalse(t.done());
            assertNull(t.review.distribution);beforeModel[0]=t.model.toString();
        });
        JSONObject before=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
        text("‹ Меню").click();text("Игровой стол");
        JSONObject expected=new JSONObject(before.toString());
        if(!modern){
            // Write the actual old schema. A modern snapshot missing a required field is corrupt.
            JSONObject old=new JSONObject(before.toString()).put("version",1);
            old.remove("paused");old.remove("modernBotPolicy");old.remove("opponentPolicyVersion");
            assertTrue(c.getSharedPreferences(TableActivity.SESSION,0).edit().putString("state",old.toString()).commit());
            expected.put("paused",old.getBoolean("autoUsed")&&!old.getBoolean("recorded"));
        }
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);
        // Wait for the live restored board, not a synthetic model alone.
        final long deadline=android.os.SystemClock.elapsedRealtime()+15000;
        final boolean[] restored={false};
        while(!restored[0]&&android.os.SystemClock.elapsedRealtime()<deadline){
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=resumedTableOrNull();
                restored[0]=t!=null&&t.model!=null&&t.playing()&&t.path.size()==1&&t.next()==0;
            });
            if(!restored[0])Thread.sleep(100);
        }
        assertTrue("Midplay session did not restore",restored[0]);
        assertSnapshotFields(expected,new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state","")));
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(modern,t.modernBotPolicy);assertEquals(modern?2:0,t.opponentPolicy());
            assertEquals(beforeModel[0],t.model.toString());assertNull(t.review.distribution);
            assertFalse(t.done());assertTrue(t.humanDecision());
            t.paused=true;t.handler.removeCallbacksAndMessages(null);
            long legal=t.model.optLong("legal");assertTrue(legal!=0);
            t.append(Long.numberOfTrailingZeros(legal));assertEquals(2,t.path.size());
            assertEquals(0,t.rounds.length());assertFalse(t.finishedRecorded);
        });
    }
    @Test public void competitiveAutoDogfood() throws Exception{
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).putInt("auto_speed",0).commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch,false);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Авто");
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();t.paused=true;t.handler.removeCallbacksAndMessages(null);
            // Exercise the real native pickup phase with a known legal
            // auction, not the unpredictable outcome of a random auction.
            t.leader=0;t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));t.load();
            assertEquals(1,t.phase());assertTrue(t.selecting());assertFalse(t.usedAuto);
        });
        new MigrationSessionTest().await("Pickup fixture did not settle", 15000, () -> {
            TableActivity t = activeTable();
            return t.foreground && t.paused && !t.busy && t.selecting() && t.sessionReady && !t.usedAuto;
        });
        DeviceChecks.tappable(device, By.pkg(PKG).text("Авто")).click();
        DeviceChecks.confirmAutoConsent(device);
        final long deadline=android.os.SystemClock.elapsedRealtime()+120000;
        final boolean[] done={false};
        while(!done[0]&&android.os.SystemClock.elapsedRealtime()<deadline){
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();done[0]=t.done();
                assertTrue(t.usedAuto);
            });
            if(!done[0])Thread.sleep(150);
        }
        assertTrue("Automatic competitive deal did not settle",done[0]);
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse(t.auto);assertEquals(1,t.rounds.length());
            assertEquals("auto",t.rounds.optJSONObject(0).optString("category"));assertEquals(2,Long.bitCount(t.discard));assertTrue(t.declared>=0);
            assertTrue(t.model.optBoolean("unplayed")||t.path.size()==30);
            assertTrue(t.finishedRecorded);
        });
        JSONObject saved=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
        assertTrue(saved.getBoolean("autoUsed"));assertTrue(saved.getBoolean("recorded"));
        autoConfirmationRejectsPendingOpponent();
    }

    // Exercise both real delivery paths while the actual consent dialog is open.
    // The worker gate fixes the event order; no sleeps or random race timing.
    private void autoConfirmationRejectsPendingOpponent() throws Exception {
        android.app.Instrumentation instrumentation=InstrumentationRegistry.getInstrumentation();
        TableActivity[] table={null};
        TableActivity.DecisionTrace[] trace={null};
        String[] key={null};
        int[] posted={0};
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();table[0]=t;assertTrue(t.done());
            t.leader=0;t.fresh(true);
            t.paused=true;t.handler.removeCallbacksAndMessages(null);
            t.seed=2026121901L;t.analysis=123;t.load();
            assertEquals(0,t.phase());assertEquals(1,t.next());assertTrue(t.auction.isEmpty());
            assertFalse(t.usedAuto);assertFalse(t.busy);
            assertFalse(t.getSharedPreferences("table",0).getBoolean(TableActivity.AUTO_ACK,false));
        });
        TableActivity identity=table[0];
        java.util.concurrent.CountDownLatch entered=new java.util.concurrent.CountDownLatch(1);
        java.util.concurrent.CountDownLatch release=new java.util.concurrent.CountDownLatch(1);
        java.util.concurrent.Future<?> gate=identity.worker.submit(()->{
            entered.countDown();
            try{
                if(!release.await(45,java.util.concurrent.TimeUnit.SECONDS))
                    throw new AssertionError("Auto consent worker gate timed out");
            }catch(InterruptedException e){Thread.currentThread().interrupt();throw new AssertionError(e);}
        });
        try{
            assertTrue("Worker gate did not start",entered.await(5,java.util.concurrent.TimeUnit.SECONDS));
            instrumentation.runOnMainSync(()->{
                TableActivity t=activeTable();assertSame(identity,t);
                t.paused=false;t.compute(2);assertTrue(t.busy);
                trace[0]=t.lastDecision;assertEquals(2,trace[0].action);
                assertEquals(0,trace[0].nativeStartedNanos);
                key[0]=t.decisionKey();
                try{
                    java.lang.reflect.Method post=TableActivity.class.getDeclaredMethod("postAtPosition",int.class,Runnable.class);
                    post.setAccessible(true);
                    post.invoke(t,0,(Runnable)()->posted[0]++);
                }catch(ReflectiveOperationException e){throw new AssertionError(e);}
                Button auto=t.actionCache.get("auto");
                assertNotNull(auto);assertTrue(auto.isEnabled());assertTrue(auto.performClick());
            });
            UiObject2 confirm=device.wait(Until.findObject(By.res("android","button1").pkg(PKG)),15000);
            assertNotNull(confirm);assertTrue("Авто".equalsIgnoreCase(confirm.getText()));
            instrumentation.waitForIdleSync();
            instrumentation.runOnMainSync(()->assertEquals("Queued position action ran while consent was open",0,posted[0]));
        }finally{release.countDown();}
        gate.get(5,java.util.concurrent.TimeUnit.SECONDS);
        identity.worker.submit(()->{}).get(30,java.util.concurrent.TimeUnit.SECONDS);
        instrumentation.waitForIdleSync();
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertSame(identity,t);assertSame(trace[0],t.lastDecision);
            assertTrue(trace[0].nativeStartedNanos>0);
            assertTrue(trace[0].nativeFinishedNanos>=trace[0].nativeStartedNanos);
            assertEquals("Pending native result was not delivered",1,trace[0].callbacks);
            assertEquals("Pending opponent committed during Auto consent",0,trace[0].accepted);
            assertEquals("Position advanced during Auto consent",key[0],t.decisionKey());
            assertFalse(t.auto);assertFalse(t.usedAuto);assertFalse(t.busy);
            DiagnosticProbe.note("auto-modal-regression callbacks="+trace[0].callbacks+" accepted="+trace[0].accepted+" posted="+posted[0]);
        });
        DeviceChecks.confirmAutoConsent(device);
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertSame(identity,t);
            assertTrue("Consent did not start Auto",t.auto);assertTrue(t.usedAuto);
            DiagnosticProbe.note("auto-modal-regression-confirmed");
            t.setAuto(false);
        });
    }
    private void prepareAutoPickup(TableActivity t){
        t.seed=2026120603L;t.analysis=123;t.leader=0;t.paused=true;t.hold=false;
        t.auction.clear();t.auction.addAll(Arrays.asList(0,-1,-1));
        t.defence.clear();t.path.clear();t.discard=t.selected=0;t.declared=-1;
        t.adviceLog=new JSONArray();t.load();
        assertEquals(1,t.phase());
        t.selected=Long.lowestOneBit(t.model.optLong("own"));
        t.render();
    }

    private JSONObject loggedChoice(TableActivity t,String kind){
        for(int i=0;i<t.adviceLog.length();i++){
            JSONObject row=t.adviceLog.optJSONObject(i);
            if(kind.equals(row.optString("kind")))return row.optJSONObject("payload");
        }
        throw new AssertionError("Missing "+kind+" decision");
    }

    @Test public void autoPickupAndDeclarationAcrossAdviceModes()throws Exception{
        android.app.Instrumentation instrumentation=InstrumentationRegistry.getInstrumentation();
        Context context=instrumentation.getTargetContext();
        SharedPreferences settings=context.getSharedPreferences("table",0);
        context.getSharedPreferences("words",0).edit().clear().commit();
        context.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        settings.edit().clear().putInt("samples",8).putInt("auto_speed",2).commit();
        Intent launch=context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
        launchHome(launch);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Авто");
        instrumentation.runOnMainSync(()->assertEquals(TableActivity.ADVICE_FULL,activeTable().autoAdviceMode));

        long expectedPair=0;int expectedBid=-1;
        for(int visibility:new int[]{TableActivity.ADVICE_FULL,TableActivity.ADVICE_ACTION,TableActivity.ADVICE_OFF}){
            Map<Integer,String> shown=new HashMap<>();
            long[] pair={0},required={0};int[] bid={-1};
            android.text.TextWatcher[] observer={null};
            instrumentation.runOnMainSync(()->{
                TableActivity t=activeTable();prepareAutoPickup(t);
                t.settings();
                android.widget.Spinner choices=t.settingsDialog.findViewById(R.id.settings_auto_advice);
                choices.setSelection(visibility);
                t.settingsDialog.getButton(android.app.AlertDialog.BUTTON_POSITIVE).performClick();
            });
            instrumentation.runOnMainSync(()->{
                TableActivity t=activeTable();
                assertEquals(visibility,settings.getInt(TableActivity.AUTO_ADVICE_MODE,-1));
                assertEquals(visibility,t.autoAdviceMode);
                required[0]=t.selected;
                observer[0]=new android.text.TextWatcher(){
                    public void beforeTextChanged(CharSequence value,int start,int count,int after){}
                    public void onTextChanged(CharSequence value,int start,int before,int count){
                        String message=value.toString();
                        if(t.auto&&(message.startsWith("Рекомендуемый снос")||message.startsWith("Рекомендуемый контракт"))){
                            assertEquals(View.VISIBLE,t.side.getVisibility());
                            shown.put(t.phase(),message);
                        }
                    }
                    public void afterTextChanged(android.text.Editable value){}
                };
                t.detail.addTextChangedListener(observer[0]);
                t.setAuto(true);
            });
            long deadline=android.os.SystemClock.elapsedRealtime()+30000;
            while(bid[0]<0&&android.os.SystemClock.elapsedRealtime()<deadline){
                instrumentation.runOnMainSync(()->{
                    TableActivity t=activeTable();
                    if(t.declared<0)return;
                    assertTrue(t.auto);
                    t.detail.removeTextChangedListener(observer[0]);
                    assertTrue(t.actionCache.get("auto").performClick());
                    assertFalse(t.auto);assertTrue(t.paused);
                    pair[0]=t.discard;bid[0]=t.declared;
                    JSONObject discard=loggedChoice(t,"auto-discard");
                    JSONObject declaration=loggedChoice(t,"auto-declaration");
                    assertEquals(pair[0],discard.optLong("recommendedDiscard"));
                    assertEquals(pair[0],declaration.optLong("recommendedDiscard"));
                    assertEquals(bid[0],discard.optInt("recommendedBid"));
                    assertEquals(t.samples,discard.optInt("worlds"));assertEquals(t.samples,declaration.optInt("worlds"));
                    assertEquals(t.samples,discard.optJSONObject("result").optInt("uniqueWorlds"));
                    assertEquals(PickupAdvisor.POLICY,declaration.optJSONObject("result").optString("policy"));
                    assertEquals(bid[0],declaration.optInt("recommendedBid"));
                    assertEquals(required[0],required[0]&pair[0]);
                    if(visibility==TableActivity.ADVICE_OFF){
                        assertTrue(shown.isEmpty());
                        assertEquals(View.GONE,t.side.getVisibility());
                    }else{
                        assertEquals(2,shown.size());
                        assertTrue(shown.get(1).contains(t.names(pair[0]).trim()));
                        assertTrue(shown.get(3).contains(t.bidName(bid[0])));
                        assertEquals(visibility==TableActivity.ADVICE_FULL,shown.get(1).contains("Выполнений контракта в выборке"));
                        assertEquals(visibility==TableActivity.ADVICE_FULL,shown.get(3).contains("Выполнений контракта в выборке"));
                    }
                });
                if(bid[0]<0)Thread.sleep(25);
            }
            assertTrue("Autoplay did not declare",bid[0]>=0);
            if(visibility==TableActivity.ADVICE_FULL){expectedPair=pair[0];expectedBid=bid[0];}
            else{assertEquals(expectedPair,pair[0]);assertEquals(expectedBid,bid[0]);}
        }
        text("‹ Меню").click();text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);
        long resumeDeadline=android.os.SystemClock.elapsedRealtime()+10000;
        boolean[] resumed={false};
        String[] lifecycle={""};
        while(!resumed[0]&&android.os.SystemClock.elapsedRealtime()<resumeDeadline){
            instrumentation.runOnMainSync(()->{
                TableActivity t=resumedTableOrNull();
                resumed[0]=t!=null&&t.competitive&&t.sessionReady;
                StringBuilder states=new StringBuilder();
                for(Stage stage:Stage.values()){
                    for(Activity activity:ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(stage))
                        states.append(stage).append(':').append(activity.getClass().getSimpleName()).append(' ');
                }
                lifecycle[0]=states.toString();
            });
            if(!resumed[0])Thread.sleep(50);
        }
        assertTrue("Competitive table did not resume: "+lifecycle[0],resumed[0]);
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(TableActivity.ADVICE_OFF,t.autoAdviceMode);
            assertFalse(t.auto);
        });
    }

    @Test public void stoppingAutoInvalidatesQueuedPickupAndDelayedDeclaration()throws Exception{
        android.app.Instrumentation instrumentation=InstrumentationRegistry.getInstrumentation();
        Context context=instrumentation.getTargetContext();
        context.getSharedPreferences("words",0).edit().clear().commit();
        context.getSharedPreferences("table",0).edit().clear().putInt("samples",8).commit();
        context.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
        launchHome(launch);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Авто");
        TableActivity[] table={null};
        instrumentation.runOnMainSync(()->{table[0]=activeTable();prepareAutoPickup(table[0]);});
        java.util.concurrent.CountDownLatch release=new java.util.concurrent.CountDownLatch(1);
        java.util.concurrent.Future<?> gate=table[0].worker.submit(()->{
            try{release.await(15,java.util.concurrent.TimeUnit.SECONDS);}
            catch(InterruptedException e){Thread.currentThread().interrupt();}
        });
        TableActivity.DecisionTrace[] trace={null};
        try{
            instrumentation.runOnMainSync(()->{
                TableActivity t=table[0];t.setAuto(true);t.compute(1);
                assertTrue(t.busy);trace[0]=t.lastDecision;
                assertTrue(t.actionCache.get("auto").performClick());
                assertFalse(t.busy);assertFalse(t.auto);assertTrue(t.paused);
                assertEquals(1,t.phase());assertEquals(0,t.discard);assertEquals(-1,t.declared);
            });
        }finally{release.countDown();}
        gate.get(5,java.util.concurrent.TimeUnit.SECONDS);
        table[0].worker.submit(()->{}).get(5,java.util.concurrent.TimeUnit.SECONDS);
        instrumentation.waitForIdleSync();
        instrumentation.runOnMainSync(()->{
            TableActivity t=table[0];assertEquals(1,t.phase());assertEquals(0,t.discard);assertEquals(-1,t.declared);
            assertEquals(0,trace[0].accepted);assertEquals(0,trace[0].nativeStartedNanos);
            assertEquals(0,t.adviceLog.length());
        });
        java.util.concurrent.CountDownLatch stopped=new java.util.concurrent.CountDownLatch(1);
        long[] confirmed={0};
        instrumentation.runOnMainSync(()->{
            TableActivity t=table[0];
            t.detail.addTextChangedListener(new android.text.TextWatcher(){
                boolean queued;
                public void beforeTextChanged(CharSequence value,int start,int count,int after){}
                public void onTextChanged(CharSequence value,int start,int before,int count){
                    if(queued||!t.auto||t.phase()!=3||!value.toString().startsWith("Рекомендуемый контракт"))return;
                    queued=true;
                    new android.os.Handler(android.os.Looper.getMainLooper()).post(()->{
                        assertEquals(-1,t.declared);confirmed[0]=t.discard;
                        assertTrue(t.actionCache.get("auto").performClick());stopped.countDown();
                    });
                }
                public void afterTextChanged(android.text.Editable value){}
            });
            t.setAuto(true);
        });
        assertTrue("No cancellable declaration was shown",stopped.await(30,java.util.concurrent.TimeUnit.SECONDS));
        Thread.sleep(1000);
        instrumentation.runOnMainSync(()->{
            TableActivity t=table[0];assertTrue(t.paused);assertFalse(t.auto);assertFalse(t.busy);
            assertEquals(3,t.phase());assertEquals(confirmed[0],t.discard);assertEquals(-1,t.declared);
        });
    }

    @Test public void openTrainingAuctionPassAndDirectContract()throws Exception{
        android.app.Instrumentation instrumentation=InstrumentationRegistry.getInstrumentation();
        Context context=instrumentation.getTargetContext();
        context.getSharedPreferences("words",0).edit().clear().commit();
        context.getSharedPreferences("table",0).edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        Intent launch=context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
        launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Открытые карты · точный расчёт",1);text("Торговля").click();
        text("Пас").click();
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.openTraining());assertTrue(t.auctionMode());
            assertEquals(Integer.valueOf(-1),t.auction.get(0));
            assertFalse(t.model.optJSONArray("hands").isNull(1));
            assertFalse(t.model.optJSONArray("hands").isNull(2));
        });
        text("‹ Меню").click();text("Учебный стол").click();tapChoice("Учебный стол","Открытые карты · точный расчёт",1);
        text("Пас / Распасовка").click();
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.openTraining());assertTrue(t.raspas());assertTrue(t.playing());
            assertEquals(Arrays.asList(-1,-1,-1),t.auction);assertFalse(t.model.optJSONArray("hands").isNull(1));
            assertTrue(t.trainingHelp.getText().toString().contains("Старайтесь брать меньше взяток"));
        });
        text("‹ Меню").click();text("Учебный стол").click();tapChoice("Учебный стол","Открытые карты · точный расчёт",1);
        text("Выбрать контракт").click();selectContract("6 ♠");
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertTrue(t.openTraining());assertFalse(t.auctionMode());assertTrue(t.selecting());
            assertEquals(12,Long.bitCount(t.model.optLong("own")));
            assertTrue(t.trainingHelp.getText().toString().contains("подтвердите снос"));
        });
    }

    @Test public void optionalEquivalentCardUsesTheManualPath()throws Exception{
        android.app.Instrumentation instrumentation=InstrumentationRegistry.getInstrumentation();
        Context context=instrumentation.getTargetContext();
        context.getSharedPreferences("words",0).edit().clear().commit();
        SharedPreferences settings=context.getSharedPreferences("table",0);
        settings.edit().clear().putBoolean("auto_forced",false).putInt("samples",8).commit();
        Intent launch=context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        assertNotNull(launch);launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
        launchHome(launch);
        text("Учебный стол").click();tapChoice("Учебный стол","Закрытые карты · обычная тренировка",0);text("Выбрать контракт");
        long seedFound=0,deadFound=0;
        int leadFound=-1,expected=-1;
        for(long seed=2026120900L;leadFound<0&&seed<2026120964L;seed++){
            long twelve=new JSONObject(TableActivity.state(seed,123,2,4,0,new int[0],8,false,0)).getLong("own");
            long first=Long.lowestOneBit(twelve),dead=first|Long.lowestOneBit(twelve&~first);
            for(int lead=0;lead<32;lead++){
                JSONObject view;
                try{view=new JSONObject(TableActivity.state(seed,123,2,4,dead,new int[]{lead},8,false,0));}
                catch(IllegalArgumentException notLegal){continue;}
                int card=EquivalentCards.choose(view.optLong("legal"),view.optLong("own"),dead,1L<<lead,123);
                if(card>=0){seedFound=seed;deadFound=dead;leadFound=lead;expected=card;break;}
            }
        }
        assertTrue("No public-equivalence fixture",leadFound>=0);
        long seed=seedFound,dead=deadFound;
        int lead=leadFound,card=expected;
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertFalse(t.autoEquivalent);
            t.seed=seed;t.analysis=123;t.leader=2;t.mode=4;t.open=false;
            t.discard=dead;t.path.add(lead);t.load();
            assertTrue(t.humanDecision());assertTrue(Long.bitCount(t.model.optLong("legal"))>=2);
        });
        Thread.sleep(650);
        instrumentation.runOnMainSync(()->{
            TableActivity t=activeTable();assertEquals(Arrays.asList(lead),t.path);
            t.settings();
            android.widget.CheckBox equivalent=t.settingsDialog.findViewById(R.id.settings_equivalent);
            assertFalse(equivalent.isChecked());equivalent.setChecked(true);
            t.settingsDialog.getButton(android.app.AlertDialog.BUTTON_POSITIVE).performClick();
        });
        long deadline=android.os.SystemClock.elapsedRealtime()+5000;
        boolean[] played={false};
        while(!played[0]&&android.os.SystemClock.elapsedRealtime()<deadline){
            instrumentation.runOnMainSync(()->{
                TableActivity t=activeTable();
                if(t.path.size()<2)return;
                assertTrue(settings.getBoolean("auto_equivalent",false));
                assertEquals(card,t.path.get(1).intValue());
                assertEquals(card,loggedChoice(t,"automatic-equivalent").optInt("recommendation"));
                assertFalse(t.usedAuto);assertFalse(t.usedHint);played[0]=true;
            });
            if(!played[0])Thread.sleep(25);
        }
        assertTrue("The manual table did not perform the equivalent move",played[0]);
    }

    @Test public void sixDealPositionRotationAndRestore() throws Exception{
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        c.getSharedPreferences("words",0).edit().clear().commit();
        c.getSharedPreferences("table",0).edit().clear().putInt("samples",8).putBoolean("reveal_unplayed_0",true).commit();
        c.getSharedPreferences(TableActivity.SESSION,0).edit().clear().commit();
        Intent launch=c.getPackageManager().getLaunchIntentForPackage(c.getPackageName());assertNotNull(launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);launchHome(launch);
        text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Сделать заявку");
        // Do not set or force the actual starting position. All three are
        // permitted; verify subsequent rotation relative to the stored start.
        final int[] startSeat={-1};
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();startSeat[0]=t.leader;
            assertTrue(t.leader>=0&&t.leader<3);assertEquals(1,t.dealNumber);
        });
        assertEquals(startSeat[0],new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0)
            .getString("state","")).getInt("leader"));
        // Leader 2 is an opponent declarer whose first whist decision is
        // human: an in-progress restore cannot race a scheduled bot action.
        final int legacyIndex=(2-startSeat[0]+3)%3;
        final int modernIndex=legacyIndex+3;
        for(int deal=0;deal<6;deal++){
            final int i=deal,expectedLeader=(startSeat[0]+i)%3;
            final boolean legacy=i==legacyIndex;
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();t.paused=true;t.handler.removeCallbacksAndMessages(null);
                assertEquals(i+1,t.dealNumber);assertEquals(expectedLeader,t.leader);
                // Auction history empty until test starts the real native auction.
                // A bot may already have spoken after fresh/restore; clear
                // only the test setup before verifying the opening actor.
                t.auction.clear();t.load();assertEquals(t.leader,t.next());
            });
            assertDisplayedPositions(c,"position-rotation-"+i+"-auction");
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->assertPositionDrawing(activeTable()));
            if(i==0){
                final TableActivity[] current=new TableActivity[1];
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->current[0]=activeTable());
                rotateTable(true,current[0]);
                assertDisplayedPositions(c,"position-rotation-portrait-auction");
                rotateTable(false,current[0]);
            }
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();
                // Generate a genuine legacy-policy opponent-declarer session,
                // then remove the version flag from the stored snapshot below.
                if(legacy)t.modernBotPolicy=false;
                t.auction.addAll(Arrays.asList(0,-1,-1));t.load();
                assertEquals(t.leader,t.declarer());
                if(t.declarer()==0){
                    long own=t.model.optLong("own"),first=Long.lowestOneBit(own);
                    t.discard=first|Long.lowestOneBit(own&~first);t.declared=0;t.load();
                }
                assertEquals(4,t.phase());
            });
            assertDisplayedPositions(c,"position-rotation-"+i+"-whist");
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->assertPositionDrawing(activeTable()));
            if(legacy||i==modernIndex){
                // Save a real undecided whist phase before closing the
                // activity. Both versions must restore the same declaration
                // and public state; legacy snapshots omit the policy flag.
                final String[] beforeModel={null};
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertEquals(0,t.next());assertEquals(4,t.phase());
                    assertFalse(t.done());assertEquals(legacy?false:true,t.modernBotPolicy);
                    assertNull(t.review.distribution);beforeModel[0]=t.model.toString();
                });
                String before=c.getSharedPreferences(TableActivity.SESSION,0).getString("state","");
                text("‹ Меню").click();text("Игровой стол");
                if(legacy){
                    JSONObject old=new JSONObject(before);
                    old.put("version",1);old.remove("paused");
                    old.remove("modernBotPolicy");old.remove("opponentPolicyVersion");
                    assertTrue(c.getSharedPreferences(TableActivity.SESSION,0).edit().putString("state",old.toString()).commit());
                }
                text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Вист");
                JSONObject expected=new JSONObject(before);
                if(legacy)expected.put("paused",expected.getBoolean("autoUsed")&&!expected.getBoolean("recorded"));
                assertSnapshotFields(expected,new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state","")));
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertEquals(expectedLeader,t.leader);assertEquals(4,t.phase());
                    assertEquals(!legacy,t.modernBotPolicy);assertEquals(beforeModel[0],t.model.toString());
                    assertNull(t.review.distribution);
                    t.paused=true;t.handler.removeCallbacksAndMessages(null);
                });
                assertDisplayedPositions(c,"position-rotation-"+i+"-restored-whist");
            }
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                TableActivity t=activeTable();assertEquals(4,t.phase());
                t.defence.addAll(Arrays.asList(0,0));t.load();
                assertTrue(t.done());assertEquals(i+1,t.rounds.length());
                try{
                    JSONObject f=DealExport.fixture(t);
                    assertEquals(expectedLeader,f.getInt("firstHand"));
                    assertEquals((expectedLeader+1)%3,f.getInt("secondHand"));
                    assertEquals((expectedLeader+2)%3,f.getInt("thirdHand"));
                    assertEquals(expectedLeader,f.getJSONArray("auction").getJSONObject(0).getInt("seat"));
                    assertEquals(legacy?"legacy-auction-floor-v1":"pickup-success-then-level-v2",f.getString("opponentContractPolicy"));
                    if(legacy)assertEquals(0,f.getInt("finalBid"));
                }catch(JSONException ex){throw new AssertionError(ex);}
            });
            InstrumentationRegistry.getInstrumentation().waitForIdleSync();device.waitForIdle();
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->assertReviewGeometry(activeTable()));
            if(legacy||i==modernIndex){
                String before=c.getSharedPreferences(TableActivity.SESSION,0).getString("state","");
                text("‹ Меню").click();text("Игровой стол");
                if(legacy){
                    // Simulate a pre-policy-version v1 snapshot on disk after
                    // the original activity has stopped saving.
                    JSONObject old=new JSONObject(before);
                    assertFalse(old.getBoolean("modernBotPolicy"));
                    old.put("version",1);old.remove("paused");
                    old.remove("modernBotPolicy");old.remove("opponentPolicyVersion");
                    assertTrue(c.getSharedPreferences(TableActivity.SESSION,0).edit().putString("state",old.toString()).commit());
                }
                text("Игровой стол").click();tapChoice("Конвенция","Сочи",0);text("Следующая раздача");
                JSONObject after=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
                JSONObject expected=new JSONObject(before);
                if(legacy)expected.put("paused",expected.getBoolean("autoUsed")&&!expected.getBoolean("recorded"));
                assertSnapshotFields(expected,after);
                InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
                    TableActivity t=activeTable();assertEquals(expectedLeader,t.leader);assertTrue(t.done());
                    assertEquals(!legacy,t.modernBotPolicy);
                    try{
                        JSONObject f=DealExport.fixture(t);
                        assertEquals(legacy?"legacy-auction-floor-v1":"pickup-success-then-level-v2",f.getString("opponentContractPolicy"));
                        if(legacy)assertEquals(0,f.getInt("finalBid"));
                    }catch(JSONException ex){throw new AssertionError(ex);}
                });
            }
            if(i<5)text("Следующая раздача").click();
        }
        // Strict policy parsing: missing means legacy, malformed does not.
        assertFalse(TableActivity.snapshotPolicy(new JSONObject()));
        assertTrue(TableActivity.snapshotPolicy(new JSONObject().put("modernBotPolicy",true)));
        assertEquals(1,TableActivity.snapshotOpponentPolicy(new JSONObject().put("modernBotPolicy",true)));
        assertEquals(2,TableActivity.snapshotOpponentPolicy(new JSONObject().put("modernBotPolicy",true).put("opponentPolicyVersion",2)));
        assertEquals(0,TableActivity.snapshotOpponentPolicy(new JSONObject().put("modernBotPolicy",false)));
        for(Object invalid:new Object[]{1,3,"2",JSONObject.NULL}){
            try{TableActivity.snapshotOpponentPolicy(new JSONObject().put("modernBotPolicy",true).put("opponentPolicyVersion",invalid));fail("Malformed revision accepted");}
            catch(JSONException expected){}
        }
        assertFalse(TableActivity.snapshotPolicy(new JSONObject().put("modernBotPolicy",false)));
        for(Object invalid:new Object[]{"true",1,JSONObject.NULL}){
            try{TableActivity.snapshotPolicy(new JSONObject().put("modernBotPolicy",invalid));fail("Malformed policy accepted");}
            catch(JSONException expected){}
        }
        // Prevent exactly-one-card auto play from racing the restore assertions.
        c.getSharedPreferences("table",0).edit().putBoolean("auto_forced",false).commit();
        verifyMidplayPolicyRestore(c,false);
        verifyMidplayPolicyRestore(c,true);
        // Exercise the new-pool code path as well; do not require a different
        // random seat (one third of legitimate fresh draws repeat it).
        InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{
            TableActivity t=activeTable();t.resetPool();
            assertEquals(1,t.dealNumber);assertEquals(0,t.rounds.length());
            assertTrue(t.leader>=0&&t.leader<3);assertTrue(t.modernBotPolicy);
            assertArrayEquals(new int[3],t.pool);assertArrayEquals(new int[3],t.mountain);
            try{
                JSONObject saved=new JSONObject(c.getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
                assertEquals(t.leader,saved.getInt("leader"));
            }catch(JSONException ex){throw new AssertionError(ex);}
        });
    }

}
