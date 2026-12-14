package org.preferanslab;

import static org.junit.Assert.*;

import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.ScrollView;
import android.widget.TextView;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.EnumSet;
import java.util.List;
import java.util.Map;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageFourExperimentVerification {
    static Context app(){return RuntimeEnvironment.getApplication();}
    static AutomaticExperiment.Config config(int count,int cards,int budget,boolean misere) {
        return new AutomaticExperiment.Config(count,cards,budget,4,misere,16417,496913,PairedExperiment.VOTE);
    }
    static AutomaticExperiment.Control ordinary(){return new AutomaticExperiment.Control(StageFourExperimentVerification::cool);}
    private static DeviceResources.Snapshot cool() {
        DeviceResources.Snapshot snapshot=new DeviceResources.Snapshot();
        snapshot.status=0;
        snapshot.headroom=Float.NaN;
        return snapshot;
    }
    static JSONObject play(AutomaticExperiment.Config c,int index,AutomaticExperiment.Control control,long limit) throws JSONException {
        return new JSONObject(AutomaticExperiment.executeDeal(c.count,index,c.cards,c.budget,c.dealSeed,c.analysisSeed,
                c.trump,c.misere,c.policy,control,limit));
    }
    private static AutomaticExperimentArchive store(Path directory) {
        return new AutomaticExperimentArchive(directory.toFile(),AutomaticExperimentArchive.MAX_BYTES);
    }
    private static Path root() throws IOException {return Files.createTempDirectory(app().getCacheDir().toPath(),"automatic-test-");}
    private static AutomaticExperimentArchive.Progress publish(AutomaticExperimentArchive archive,AutomaticExperimentArchive.Run run,
                                                                JSONObject output,boolean consumed) throws Exception {
        var before=archive.begin(run,run.progress,0,0,"fixture");
        return archive.publish(run,before,output,consumed,0,0,0,0,"fixture");
    }

    @Test public void actualOneAndThousandIndexedDealsUseExactlyOnceAccounting() throws Exception {
        JSONArray measured=new JSONArray();
        for(int count:new int[]{1,1000}) {
            Path dir=root();
            var archive=store(dir);
            var run=archive.create(config(count,1,1,false));
            var worker=new AutomaticExperiment.Worker(archive,run,ordinary());
            var processor=java.lang.management.ManagementFactory.getThreadMXBean();
            long wall=System.nanoTime(), cpu=processor.getCurrentThreadCpuTime();
            worker.perform();
            wall=System.nanoTime()-wall;
            cpu=processor.getCurrentThreadCpuTime()-cpu;
            assertFalse(worker.running);
            assertEquals(worker.storageError,"",worker.storageError);
            assertEquals("complete",worker.progress.state);
            assertEquals(count,worker.progress.complete);
            assertEquals(count,worker.progress.attempts);
            assertEquals(0,worker.progress.evaluated); // All actions are forced in one-card fixtures.
            var reopened=store(dir).recover(run.id);
            assertEquals(count,reopened.progress.complete);
            assertEquals(count,reopened.progress.next);
            assertFalse(reopened.canResume());
            assertEquals(0,reopened.progress.failed);
            var last=archive.deal(reopened,count-1);
            assertArrayEquals(DealArchive.integers(play(run.config,count-1,ordinary(),20_000).getJSONArray("path"),30),last.path);
            long bytes;
            try(var paths=Files.walk(dir)){
                bytes=paths.filter(Files::isRegularFile).mapToLong(path->path.toFile().length()).sum();
            }
            measured.put(new JSONObject().put("deals",count).put("positions",count*3).put("attempts",worker.progress.attempts)
                    .put("hostElapsedNs",wall).put("hostThreadCpuNs",cpu)
                    .put("appClockElapsedMs",worker.progress.elapsed).put("appClockCpuMs",worker.progress.cpu)
                    .put("archiveBytes",bytes).put("actualAllocations",worker.progress.evaluated));
        }
        artifact("wp8-scale.json",measured.toString()+"\n");
    }

    @Test public void processCheckpointRecoveryKeepsCompletedRecordsAndRejectsDuplicatePublication() throws Exception {
        Path dir=root();
        var c=config(3,3,7,true);
        var archive=store(dir);
        var run=archive.create(c);
        var before=archive.begin(run,run.progress,0,0,"fixture");
        String expected=play(c,0,ordinary(),20_000).toString();
        assertNotNull(before);
        var recovered=store(dir).recover(run.id);
        assertEquals("interrupted",recovered.progress.state);
        assertEquals(0,recovered.progress.complete);
        assertEquals(AutomaticExperiment.DEAL_MS,recovered.progress.lostBudget);
        assertTrue(Files.readString(dir.resolve(run.id).resolve("partial-1.json")).contains("process-interrupted"));
        assertTrue(Files.readString(dir.resolve(run.id).resolve("partial-1.json")).contains("\"evaluated\":null"));
        var retry=archive.begin(recovered,recovered.progress,0,0,"fixture");
        assertEquals(expected,play(c,0,ordinary(),20_000).toString());
        archive.appendOutcome(recovered,retry,new JSONObject(expected),true,0,0,0,0,"fixture");
        try {
            archive.appendOutcome(recovered,retry,new JSONObject(expected),true,0,0,0,0,"fixture");
            fail("duplicate publication succeeded");
        } catch(IOException expectedConflict) { assertTrue(expectedConflict.getMessage().contains("существует")); }
        var first=store(dir).recover(run.id);
        assertEquals(1,first.progress.complete);
        assertEquals(2,first.progress.attempts);
        var again=store(dir).recover(run.id);
        assertEquals(first.progress.document(first).toString(),again.progress.document(again).toString());
        assertEquals(expected,archive.deal(again,0).outcome.toString());
        assertEquals(play(c,1,ordinary(),20_000).toString(),play(c,1,ordinary(),20_000).toString());
    }

    @Test public void pauseStopThermalDeadlineAndRunBudgetsRetainHonestCounts() throws Exception {
        var c=config(2,3,64,false);
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(c);
        var pause=ordinary();
        pause.pause();
        JSONObject partial=play(c,0,pause,20_000);
        assertEquals("paused",partial.getString("status"));
        assertEquals(0,partial.getJSONArray("path").length());
        publish(archive,run,partial,false);
        assertEquals(0,run.progress.complete);
        assertEquals("paused",run.progress.state);
        assertTrue(run.canResume());

        var slow=new AutomaticExperiment.Control(()->{
            try{Thread.sleep(15);}catch(InterruptedException e){Thread.currentThread().interrupt();}
            return cool();
        });
        JSONObject timed=play(c,0,slow,1);
        assertEquals("deadline",timed.getString("status"));
        publish(archive,run,timed,true);
        assertEquals(1,run.progress.failed);
        assertEquals(0,run.progress.complete);

        var thermal=new AutomaticExperiment.Control(()->{
            DeviceResources.Snapshot value=cool();value.status=4;return value;
        });
        var hot=new AutomaticExperiment.Worker(archive,run,thermal);
        hot.perform();
        assertEquals(hot.storageError,"",hot.storageError);
        assertEquals("resource-stop",hot.progress.state);
        assertEquals(1,hot.progress.next);
        assertEquals(2,hot.progress.attempts);
        assertTrue(run.canResume());

        var stop=ordinary();
        stop.stop();
        var stopped=new AutomaticExperiment.Worker(archive,run,stop);
        stopped.perform();
        assertEquals("stopped",stopped.progress.state);
        assertFalse(run.canResume());
        var exhausted=archive.create(c);
        archive.finish(exhausted,exhausted.progress,"paused",AutomaticExperiment.RUN_MS,0,"fixture");
        assertFalse(exhausted.canResume());
        assertEquals(0,exhausted.progress.complete);
    }

    @Test public void rejectsOldCorruptMissingAndOutOfSpaceRecords() throws Exception {
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(2,2,7,false));
        publish(archive,run,play(run.config,0,ordinary(),20_000),true);
        Path deal=dir.resolve(run.id).resolve("deal-0.json");
        byte[] intact=Files.readAllBytes(deal);
        Files.writeString(deal,"{");
        try {store(dir).recover(run.id); fail("truncated file recovered");}
        catch(IOException|JSONException expected){assertArrayEquals(new byte[]{'{'} , Files.readAllBytes(deal));}
        Files.write(deal,intact);
        Path identity=dir.resolve(run.id).resolve("identity.json");
        JSONObject old=new JSONObject(Files.readString(identity));
        old.remove("sha256");
        old.put("schema","org.preferanslab.automatic-run/0");
        old.put("sha256",PairedExperimentArchive.hash(old.toString()));
        Files.writeString(identity,old.toString());
        try {archive.recover(run.id);fail("obsolete schema was accepted");}
        catch(JSONException expected){assertTrue(expected.getMessage().contains("версия"));}
        assertArrayEquals(intact,Files.readAllBytes(deal));

        var limited=new AutomaticExperimentArchive(root().toFile(),2300);
        var small=limited.create(config(1,4,7,false));
        var pending=limited.begin(small,small.progress,0,0,"");
        try{limited.publish(small,pending,play(small.config,0,ordinary(),20_000),true,0,0,0,0,"");fail("quota ignored");}
        catch(IOException expected){assertTrue(expected.getMessage().contains("лимит"));}
        assertEquals(0,small.progress.complete);
        Path file=Files.createTempFile(root(),"not-directory",".tmp");
        try{store(file).create(config(1,1,1,false));fail("File used as a directory");}
        catch(IOException expected){assertTrue(Files.isRegularFile(file));}

        var missing=archive.create(config(1,1,1,false));
        publish(archive,missing,play(missing.config,0,ordinary(),20_000),true);
        Files.delete(dir.resolve(missing.id).resolve("deal-0.json"));
        try{archive.recover(missing.id);fail("missing committed deal reported complete");}
        catch(JSONException expected){assertTrue(expected.getMessage().contains("последовательность"));}
    }

    @Test public void storedActorObservationAndPortableReplayDoNotTouchOtherRecords() throws Exception {
        String[] names={"competitive_rounds_v1","cardplay_stats_v1","competitive_session_v1",TrainingScenario.STORE};
        List<Map<String,?>> saved=new ArrayList<>();
        for(String name:names) {
            assertTrue(app().getSharedPreferences(name,0).edit().putString("fixture","keep "+name).commit());
            saved.add(app().getSharedPreferences(name,0).getAll());
        }
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(1,4,16,true));
        publish(archive,run,play(run.config,0,ordinary(),20_000),true);
        var record=archive.deal(run,0);
        byte[] immutable=Files.readAllBytes(dir.resolve(run.id).resolve("deal-0.json"));
        int step=1;
        var scenario=record.training(step,false);
        assertTrue(scenario.hindsight);
        assertFalse(scenario.open);
        assertEquals(record.observation(step).actor,scenario.viewer);
        assertArrayEquals(Arrays.copyOf(record.path,step),scenario.cursor());
        assertArrayEquals(record.path,scenario.recorded());
        JSONObject frame=scenario.at(scenario.cursor(),0,1,null);
        assertEquals(0,frame.getInt("next"));
        assertEquals(record.observation(step).own,frame.getLong("own"));
        assertTrue(frame.getJSONArray("hands").isNull(1));
        assertTrue(frame.getJSONArray("hands").isNull(2));
        var imported=TrainingScenario.fromPortable(record.training(step,true).export());
        assertTrue(imported.hindsight);
        assertArrayEquals(record.path,imported.recorded());
        try(var table=Robolectric.buildActivity(TableActivity.class,new Intent(app(),TableActivity.class)
                .putExtra(TrainingScenario.EXTRA,scenario.document().toString())).setup()) {
            assertFalse(table.get().competitive);
            assertEquals(step,table.get().path.size());
            table.get().rewind();
            assertEquals(0,table.get().path.size());
        }
        for(int i=0;i<names.length;i++)assertEquals(saved.get(i),app().getSharedPreferences(names[i],0).getAll());
        assertArrayEquals(immutable,Files.readAllBytes(dir.resolve(run.id).resolve("deal-0.json")));
    }

    @Test public void laboratoryRoutesToNewScreenAndExecutesAtLargeFont() throws Exception {
        var shadows=Shadows.shadowOf(Looper.getMainLooper());
        try(var home=Robolectric.buildActivity(HomeActivity.class).setup()){
            home.get().laboratory();
            var dialog=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
            assertNotNull(dialog.getListView());
            dialog.getListView().performItemClick(dialog.getListView().getChildAt(3),3,3);
            Intent intent=Shadows.shadowOf(home.get()).getNextStartedActivity();
            assertEquals(AutomaticExperimentsActivity.class.getName(),intent.getComponent().getClassName());
            try(var screen=Robolectric.buildActivity(AutomaticExperimentsActivity.class,intent).setup()){
                var cfg=new android.content.res.Configuration(screen.get().getResources().getConfiguration());
                cfg.fontScale=1.6f;
                screen.configurationChange(cfg);
                var actual=screen.get();
                assertEquals(1.6f,actual.getResources().getConfiguration().fontScale,0.01f);
                View view=actual.getWindow().getDecorView();
                input(view,"Количество раздач (1–10000)").setText("1");
                input(view,"Карт на руке (1–10)").setText("2");
                input(view,"Зерно раздач").setText("16417");
                input(view,"Независимое зерно моделирования").setText("496913");
                assertTrue(find(view,"Начать эксперимент").performClick());
                await(()->AutomaticExperiment.current()!=null && !AutomaticExperiment.current().running);
                assertEquals("complete",AutomaticExperiment.current().progress.state);
                await(()->find(view,"Результаты эксперимента")!=null);
                assertNotNull(find(view,"Все раздачи и ошибки"));
                screenshot(view,400,800,"wp8-portrait-large",false);
                assertTrue(find(view,"Каталог и отбор раздач").performClick());
                await(()->find(view,"Отбор раздач")!=null);
                screenshot(view,680,400,"wp9-catalogue-landscape-large",true);
                assertTrue(find(view,"Все раздачи и ошибки").performClick());
                await(()->{
                    var latest=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
                    return latest!=null && latest.isShowing() && latest.getListView()!=null;
                });
                var list=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().getListView();
                list.performItemClick(list.getChildAt(0),0,0);
                await(()->{
                    var latest=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
                    return latest!=null && find(latest.getWindow().getDecorView(),"Учебный стол · закрытый расчёт")!=null;
                });
                View buttons=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().getWindow().getDecorView();
                assertTrue(find(buttons,"Учебный стол · закрытый расчёт").performClick());
                Intent[] replay={null};
                await(()->(replay[0]=Shadows.shadowOf(actual).getNextStartedActivity())!=null);
                assertEquals(TableActivity.class.getName(),replay[0].getComponent().getClassName());
                assertTrue(TrainingScenario.validate(new JSONObject(replay[0].getStringExtra(TrainingScenario.EXTRA))).hindsight);
            }
        }
        shadows.idle();
    }

    @Test public void dealFindingsPreserveSubjectAndOpeningSeatWhileDecisionReplayKeepsActor() throws Exception {
        var config=config(18,4,20,true);
        var archive=new AutomaticExperimentArchive(app());
        var run=archive.create(config);
        List<String> paths=new ArrayList<>();
        Path directory=app().getFilesDir().toPath().resolve("automatic-experiments-v1").resolve(run.id);
        for(int n=0;n<config.count;n++) {
            publish(archive,run,play(config,n,ordinary(),20_000),true);
            paths.add(Files.readString(directory.resolve("deal-"+n+".json")));
        }
        String[] stores={"competitive_rounds_v1","cardplay_stats_v1","competitive_session_v1",TrainingScenario.STORE};
        List<Map<String,?>> saved=new ArrayList<>();
        for(String name:stores){
            var preferences=app().getSharedPreferences(name,0);
            assertTrue(preferences.edit().putString("siv-r02","preserve "+name).commit());
            saved.add(preferences.getAll());
        }
        var settings=new DealTriage.Settings(EnumSet.allOf(DealTriage.Category.class),30,128,0.10,0.25,0.05,3);
        var catalogue=DealTriage.scan(archive,run,settings,null);
        JSONArray proof=new JSONArray();
        try(var controller=Robolectric.buildActivity(AutomaticExperimentsActivity.class).setup()){
            var activity=controller.get();
            View screen=activity.getWindow().getDecorView();
            assertTrue(find(screen,"Архив запусков").performClick());
            clickDialogRow(0);
            await(()->find(screen,"Каталог и отбор раздач")!=null);
            assertTrue(find(screen,"Каталог и отбор раздач").performClick());
            await(()->find(screen,"Пороги, категории и пределы")!=null);
            assertTrue(find(screen,"Пороги, категории и пределы").performClick());
            var limits=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
            input(limits.getWindow().getDecorView(),"Необычная длина масти от").setText("3");
            assertTrue(limits.getButton(android.app.AlertDialog.BUTTON_POSITIVE).performClick());
            await(()->find(screen,DealTriage.Category.DISTRIBUTION.label+" · "+catalogue.count(DealTriage.Category.DISTRIBUTION))!=null);
            for(var category:new DealTriage.Category[]{DealTriage.Category.MISERE,DealTriage.Category.DISTRIBUTION}) {
                List<DealTriage.Finding> rows=catalogue.rows.get(category);
                int row=0;
                while(row<rows.size()&&rows.get(row).subjectSeat==archive.deal(run,rows.get(row).deal).leader)row++;
                assertTrue("fixture must have different subject and opening seats for "+category,row<rows.size());
                DealTriage.Finding hit=rows.get(row);
                var record=archive.deal(run,hit.deal);
                assertEquals(-1,hit.step);
                assertEquals(-1,hit.actor);
                assertTrue(hit.document().isNull("step"));
                assertTrue(hit.document().isNull("actor"));
                assertEquals(hit.subjectSeat,hit.document().getInt("subjectSeat"));
                String subject="Наблюдение по раздаче · игрок "+(hit.subjectSeat+1);
                assertTrue(find(screen,category.label+" · "+catalogue.count(category)).performClick());
                clickDialogRow(0); // Keep the catalogue ranking.
                var list=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().getListView();
                String caption=list.getAdapter().getItem(row).toString();
                assertTrue(caption,caption.contains(subject));
                assertFalse(caption,caption.contains("· ход "));
                clickDialogRow(row);
                String action="Начало раздачи в учебном столе · закрытый расчёт";
                var details=awaitDialogAction(action);
                String detail=dialogText(details);
                assertTrue(detail,detail.contains(subject));
                assertTrue(detail,detail.contains("Начало исходной раздачи · первый ход у игрока "+(record.leader+1)));
                assertFalse(detail,detail.contains("Сведения игрока ·"));
                assertFalse(detail,detail.contains("Ход 1 · игрок"));
                if(category==DealTriage.Category.MISERE)
                    screenshot(details.getWindow().getDecorView(),430,760,"siv-r02-deal-overview",false);
                assertTrue(find(details.getWindow().getDecorView(),action).performClick());
                TrainingScenario scenario=awaitTraining(activity);
                assertEquals(record.leader,scenario.viewer);
                assertEquals(0,scenario.cursor().length);
                assertArrayEquals(record.path,scenario.recorded());
                assertTrue(scenario.hindsight);
                assertFalse(scenario.open);
                proof.put(hit.document().put("openingActor",record.leader).put("trainingViewer",scenario.viewer)
                        .put("trainingCursor",new JSONArray(scenario.cursor())).put("catalogueLabel",caption).put("overview",detail));
            }

            var category=DealTriage.Category.CLOSE;
            List<DealTriage.Finding> rows=catalogue.rows.get(category);
            int row=0;
            while(row<rows.size()&&(rows.get(row).step<=0||rows.get(row).actor==archive.deal(run,rows.get(row).deal).leader))row++;
            assertTrue("fixture must reach a non-opening decision by another actor",row<rows.size());
            var hit=rows.get(row);
            var record=archive.deal(run,hit.deal);
            assertEquals(-1,hit.subjectSeat);
            assertTrue(find(screen,category.label+" · "+catalogue.count(category)).performClick());
            clickDialogRow(0);
            var list=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().getListView();
            String caption=list.getAdapter().getItem(row).toString();
            assertTrue(caption,caption.contains("ход "+(hit.step+1)+" · игрок "+(hit.actor+1)));
            clickDialogRow(row);
            String action="Учебный стол · закрытый расчёт";
            var details=awaitDialogAction(action);
            String detail=dialogText(details);
            assertTrue(detail,detail.contains("Ход "+(hit.step+1)+" · игрок "+(hit.actor+1)));
            assertTrue(detail,detail.contains("Сведения игрока ·"));
            assertFalse(detail,detail.contains("Наблюдение по раздаче · игрок"));
            assertTrue(find(details.getWindow().getDecorView(),action).performClick());
            TrainingScenario scenario=awaitTraining(activity);
            assertEquals(hit.actor,scenario.viewer);
            assertArrayEquals(Arrays.copyOf(record.path,hit.step),scenario.cursor());
            assertArrayEquals(record.path,scenario.recorded());
            try(var table=Robolectric.buildActivity(TableActivity.class,new Intent(app(),TableActivity.class)
                    .putExtra(TrainingScenario.EXTRA,scenario.document().toString())).setup()) {
                assertFalse(table.get().competitive);
                assertEquals(hit.step,table.get().path.size());
            }
            proof.put(hit.document().put("openingActor",record.leader).put("trainingViewer",scenario.viewer)
                    .put("trainingCursor",new JSONArray(scenario.cursor())).put("catalogueLabel",caption).put("detail",detail));
        }
        for(int n=0;n<stores.length;n++)assertEquals(saved.get(n),app().getSharedPreferences(stores[n],0).getAll());
        for(int n=0;n<paths.size();n++)assertEquals(paths.get(n),Files.readString(directory.resolve("deal-"+n+".json")));
        artifact("siv-r02-navigation.json",proof.toString()+"\n");
    }

    private static void clickDialogRow(int row) throws InterruptedException {
        await(()->{
            var latest=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
            return latest!=null&&latest.isShowing()&&latest.getListView()!=null;
        });
        var list=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().getListView();
        assertTrue(list.performItemClick(list.getChildAt(row),row,row));
    }

    private static android.app.AlertDialog awaitDialogAction(String action) throws InterruptedException {
        await(()->{
            var latest=org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
            return latest!=null&&latest.isShowing()&&find(latest.getWindow().getDecorView(),action)!=null;
        });
        return org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog();
    }

    private static String dialogText(android.app.AlertDialog dialog) {
        StringBuilder text=new StringBuilder();
        appendText(dialog.getWindow().getDecorView(),text);
        return text.toString();
    }

    private static void appendText(View view,StringBuilder text) {
        if(view instanceof TextView)text.append("\n").append(((TextView)view).getText());
        if(view instanceof ViewGroup) {
            var group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++)appendText(group.getChildAt(i),text);
        }
    }

    private static TrainingScenario awaitTraining(AutomaticExperimentsActivity activity) throws Exception {
        Intent[] started={null};
        await(()->(started[0]=Shadows.shadowOf(activity).getNextStartedActivity())!=null);
        assertEquals(TableActivity.class.getName(),started[0].getComponent().getClassName());
        return TrainingScenario.validate(new JSONObject(started[0].getStringExtra(TrainingScenario.EXTRA)));
    }

    private static void await(BooleanSupplier condition) throws InterruptedException {
        long end=System.nanoTime()+TimeUnit.SECONDS.toNanos(20);
        do {
            if(condition.getAsBoolean())return;
            Shadows.shadowOf(Looper.getMainLooper()).idleFor(250,TimeUnit.MILLISECONDS);
            Thread.sleep(15);
        }while(System.nanoTime()<end);
        fail("Asynchronous host action did not finish");
    }

    private static EditText input(View view,String text) {
        if(view instanceof EditText && text.contentEquals(view.getContentDescription()))return (EditText)view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){
                EditText child=input(group.getChildAt(i),text);
                if(child!=null)return child;
            }
        }
        return null;
    }

    private static View find(View view,String text) {
        if(text.contentEquals(view.getContentDescription()==null?"":view.getContentDescription()) ||
                view instanceof TextView && text.contentEquals(((TextView)view).getText()))return view;
        if(view instanceof ViewGroup){
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++){View v=find(group.getChildAt(i),text);if(v!=null)return v;}
        }
        return null;
    }

    private static ScrollView scroll(View view) {
        if(view instanceof ScrollView)return (ScrollView)view;
        if(view instanceof ViewGroup) {
            ViewGroup g=(ViewGroup)view;
            for(int i=0;i<g.getChildCount();i++){ScrollView found=scroll(g.getChildAt(i));if(found!=null)return found;}
        }
        return null;
    }

    private static void screenshot(View view,int width,int height,String name,boolean bottom) throws IOException {
        view.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),View.MeasureSpec.makeMeasureSpec(height,View.MeasureSpec.EXACTLY));
        view.layout(0,0,width,height);
        ScrollView body=scroll(view);assertNotNull(body);
        body.scrollTo(0,bottom?Math.max(0,body.getChildAt(0).getHeight()-height):0);
        Bitmap bitmap=Bitmap.createBitmap(width,height,Bitmap.Config.ARGB_8888);
        view.draw(new Canvas(bitmap));
        String out=System.getenv("ATOMIC_EVIDENCE_DIR");
        if(out!=null)try(var stream=Files.newOutputStream(Path.of(out,name+".png"))){
            assertTrue(bitmap.compress(Bitmap.CompressFormat.PNG,100,stream));
        } finally {bitmap.recycle();}
    }

    static void artifact(String name,String text) throws IOException {
        String out=System.getenv("ATOMIC_EVIDENCE_DIR");
        if(out!=null)Files.writeString(Path.of(out,name),text);
    }
}
