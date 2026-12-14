package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.net.Uri;
import android.os.Looper;
import android.text.TextUtils;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.Predicate;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowAlertDialog;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class PairedExperimentVerification {
    private static Context app(){return RuntimeEnvironment.getApplication();}

    private static PairedExperiment.Config config(int deals,String sampler,String a,String b,String opponents) {
        return new PairedExperiment.Config(deals,7,4,6,4,true,sampler,a,b,opponents);
    }

    private static int execute(PairedExperiment.Config c,AtomicBoolean cancel,PairedExperiment.Sink sink) {
        return PairedExperiment.execute(c.deals,c.budget,c.cards,c.seed,c.trump,c.misere,
            c.sampling,c.a,c.b,c.opponents,cancel,20000,sink);
    }

    private static ArrayList<String> collect(PairedExperiment.Config config) {
        ArrayList<String> deals=new ArrayList<>();
        assertEquals(0,execute(config,new AtomicBoolean(),deals::add));
        assertEquals(config.deals,deals.size());
        return deals;
    }

    @Test public void actualJniAAControlsAndAlignedStreams() throws Exception {
        JSONArray registry=new JSONArray(PairedExperiment.registry());
        assertEquals(2,registry.length());
        assertEquals(PairedExperiment.VOTE,registry.getJSONObject(0).getString("id"));
        assertEquals(PairedExperiment.MEAN,registry.getJSONObject(1).getString("id"));
        var config=config(3,PairedExperiment.UNIFORM,PairedExperiment.MEAN,PairedExperiment.MEAN,PairedExperiment.VOTE);
        List<String> first=collect(config);
        assertEquals(first,collect(config));
        PairedExperiment.Tally tally=new PairedExperiment.Tally();
        for(int i=0;i<first.size();i++) {
            JSONObject raw=new JSONObject(first.get(i));
            assertEquals(i,raw.getInt("leader"));
            tally.add(raw,config.cards);
            JSONArray seats=raw.getJSONArray("seats");
            for(int j=0;j<3;j++) {
                JSONObject pair=seats.getJSONObject(j);
                assertEquals(j,pair.getInt("tested"));
                assertEquals(0,pair.getInt("delta"));
                assertEquals(-1,pair.getInt("firstDivergence"));
                assertEquals(pair.getJSONObject("a").toString(),pair.getJSONObject("b").toString());
                JSONArray steps=pair.getJSONObject("a").getJSONArray("decisions");
                for(int k=0;k<steps.length();k++) {
                    JSONObject step=steps.getJSONObject(k);
                    assertEquals(0,step.getInt("duplicates"));
                    assertEquals(step.getInt("denominator"),step.getInt("unique"));
                    assertEquals(step.getInt("actor")==j?PairedExperiment.MEAN:PairedExperiment.VOTE,step.getString("policy"));
                }
            }
        }
        assertEquals(9,tally.ties);
        assertEquals(0,tally.document().getDouble("clusterSE"),0);
        var different=config(6,PairedExperiment.UNIFORM,PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.MEAN);
        JSONObject sensitive=new JSONObject(collect(different).get(5)).getJSONArray("seats").getJSONObject(1);
        assertEquals(-3,sensitive.getInt("delta"));
        assertTrue(sensitive.getInt("firstDivergence")>=0);
        JSONArray a=sensitive.getJSONObject("a").getJSONArray("decisions"), b=sensitive.getJSONObject("b").getJSONArray("decisions");
        assertEquals(a.length(),b.length());
        for(int i=0;i<a.length();i++) assertEquals(a.getJSONObject(i).getString("analysisSeed"),b.getJSONObject(i).getString("analysisSeed"));
    }

    @Test public void tracedWithReplacementMatchesTheRetainedBenchmarkAndSeed() throws Exception {
        var config=new PairedExperiment.Config(2,23,4,6730303,4,true,PairedExperiment.LEGACY,
            PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.VOTE);
        List<String> raw=collect(config);
        PairedExperiment.Tally tally=new PairedExperiment.Tally();
        for(String row:raw) tally.add(new JSONObject(row),config.cards);
        Method legacy=MainActivity.class.getDeclaredMethod("runBenchmark",int.class,int.class,int.class,long.class,int.class,boolean.class);
        legacy.setAccessible(true);
        JSONObject report=new JSONObject((String)legacy.invoke(null,2,23,4,6730303L,4,true));
        JSONObject summary=tally.document();
        assertEquals(-0.5,summary.getDouble("meanSignedDelta"),0);
        assertEquals(summary.getDouble("meanSignedDelta"),report.getDouble("mean_signed_trick_delta"),0);
        assertEquals(summary.getDouble("clusterSE"),report.getDouble("cluster_standard_error"),0);
        for(String key:List.of("wins","ties","losses"))assertEquals(summary.getInt(key),report.getInt(key));
        boolean repeat=false;
        for(String row:raw) for(int seat=0;seat<3;seat++) {
            JSONArray steps=new JSONObject(row).getJSONArray("seats").getJSONObject(seat).getJSONObject("a").getJSONArray("decisions");
            for(int i=0;i<steps.length();i++) {
                JSONObject step=steps.getJSONObject(i);
                if("legacy-replacement".equals(step.getString("method"))) assertEquals(23,step.getInt("denominator"));
                repeat|=step.getInt("duplicates")>0;
            }
        }
        assertTrue(repeat);
    }

    @Test public void recordsSmallExactPositionsForAnIndependentOracle() throws Exception {
        JSONArray positions=new JSONArray();
        for(boolean misere:new boolean[]{false,true}) {
            var cfg=new PairedExperiment.Config(1,6,2,16519L,misere?4:0,misere,PairedExperiment.UNIFORM,
                PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.VOTE);
            positions.put(new JSONObject().put("config",cfg.document()).put("deal",new JSONObject(collect(cfg).get(0))));
        }
        String out=System.getenv("ATOMIC_EVIDENCE_DIR");
        if(out!=null)java.nio.file.Files.writeString(new File(out,"paired-oracle-input.json").toPath(),
            new JSONObject().put("version",1).put("positions",positions).toString()+"\n",StandardCharsets.UTF_8);
    }

    @Test public void cancelAndDeadlineNeverPublishAnUnfinishedDeal() throws Exception {
        var config=config(3,PairedExperiment.UNIFORM,PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.VOTE);
        AtomicBoolean cancel=new AtomicBoolean();
        ArrayList<String> received=new ArrayList<>();
        assertEquals(1,execute(config,cancel,row->{received.add(row);cancel.set(true);}));
        assertEquals(1,received.size());
        assertEquals(3,new JSONObject(received.get(0)).getJSONArray("seats").length());
        assertEquals(1,execute(config,cancel,row->fail("cancelled runner published output")));
        int deadline=PairedExperiment.execute(10000,10000,10,57,4,true,PairedExperiment.UNIFORM,
            config.a,config.b,config.opponents,new AtomicBoolean(),1,row->fail("deadline published unfinished deal"));
        assertEquals(2,deadline);
    }

    @Test public void interruptedRunRecoversOnlyDurablePairsAndVerifiesImportedReplay() throws Exception {
        var config=config(6,PairedExperiment.UNIFORM,PairedExperiment.VOTE,PairedExperiment.MEAN,PairedExperiment.MEAN);
        List<String> raw=collect(config);
        PairedExperimentArchive archive=new PairedExperimentArchive(app());
        String id=archive.createId();
        PairedExperiment.Tally tally=new PairedExperiment.Tally();
        JSONObject manifest=archive.create(id,config,tally);
        assertTrue(tally.document().isNull("clusterSE"));
        for (int i=0;i<5;i++) {
            archive.append(id,i,raw.get(i),0);
            tally.add(new JSONObject(raw.get(i)),config.cards);
            if(i==0){assertTrue(tally.document().isNull("clusterSE"));assertTrue(tally.document().isNull("normal95Low"));}
        }
        archive.checkpoint(id,manifest.put("summary",tally.document()).put("censored",1));
        archive.append(id,5,raw.get(5),0); // Last pair committed immediately before a simulated process exit.
        JSONObject recovered=new PairedExperimentArchive(app()).manifest(id);
        assertEquals("interrupted",recovered.getString("state"));
        assertEquals(0,recovered.getInt("censored"));
        assertEquals(6,recovered.getJSONObject("summary").getInt("completed"));
        assertEquals(recovered.toString(),archive.manifest(id).toString());

        JSONObject document=archive.deal(id,5);
        byte[] bytes=document.toString().getBytes(StandardCharsets.UTF_8);
        var replay=archive.importDeal(PortableDeal.parseDocument(bytes));
        archive.importDeal(PortableDeal.parseDocument(bytes));
        assertEquals(1,archive.imported().stream().filter(n->n.startsWith(replay.digest)).count());
        assertEquals(document.toString(),replay.document.toString());
        var seat=replay.pair(1);
        var position=replay.training(1,true);
        assertTrue(position.hindsight);
        assertTrue(position.open);
        assertEquals(seat.getInt("firstDivergence"),position.cursor().length);
        assertEquals(12,position.recorded().length);
        JSONObject end=position.at(position.recorded(),0,1,null);
        assertTrue(end.getBoolean("done"));
        assertEquals(seat.getJSONObject("b").getInt("tricks"),end.getJSONArray("tricks").getInt((replay.declarer+2)%3));
        document.getJSONObject("deal").getJSONArray("seats").getJSONObject(1).put("delta",2);
        assertThrows(JSONException.class,()->archive.importDeal(document));
        document.remove("sha256");
        document.put("sha256",hash(document.toString()));
        assertThrows("recomputed checksum cannot hide a false outcome",JSONException.class,()->archive.importDeal(document));
    }

    @Test public void realLaboratoryRouteRunsShowsCopiesAndReopensTheExactPair() throws Exception {
        app().getSharedPreferences(TableActivity.SESSION,0).edit().putString("state","competitive sentinel").commit();
        try(ActivityController<HomeActivity> route=Robolectric.buildActivity(HomeActivity.class).setup()) {
            route.get().laboratory();
            click(ShadowAlertDialog.getLatestAlertDialog(),4);
            Intent started=Shadows.shadowOf(route.get()).getNextStartedActivity();
            assertEquals(PairedExperimentsActivity.class.getName(),started.getComponent().getClassName());
            try(ActivityController<PairedExperimentsActivity> screen=Robolectric.buildActivity(PairedExperimentsActivity.class,started).setup()) {
                PairedExperimentsActivity activity=screen.get();
                View decor=activity.getWindow().getDecorView();
                EditText deals=find(decor,EditText.class,v->TextUtils.equals(v.getContentDescription(),"Независимые раздачи · 1–10 000"));
                assertNotNull(deals);
                deals.setText("2");
                android.widget.Spinner opponents=find(decor,android.widget.Spinner.class,v->TextUtils.equals(v.getContentDescription(),"Алгоритм соперников"));
                assertNotNull(opponents);
                opponents.setSelection(1);
                assertNotNull(find(decor,TextView.class,v->"6 парных сравнений · 12 розыгрышей".contentEquals(v.getText())));
                press(decor,"Запустить эксперимент");
                PairedExperiment.Run run=PairedExperiment.current();
                assertNotNull(run);
                waitFor(()->!run.running);
                assertEquals("complete",run.snapshot.getString("state"));
                Shadows.shadowOf(Looper.getMainLooper()).idleFor(250,TimeUnit.MILLISECONDS);
                assertTrue(PairedExperimentsActivity.csv(run.snapshot).contains("complete,voting@1,expected-tricks@1,expected-tricks@1"));
                screenshotBottom(decor,380,800,"paired-results");
                android.content.ClipboardManager clipboard=(android.content.ClipboardManager)activity.getSystemService(Context.CLIPBOARD_SERVICE);
                press(decor,"Копировать JSON отчёта");
                assertEquals(run.snapshot.toString(),clipboard.getPrimaryClip().getItemAt(0).getText().toString());
                ShadowAlertDialog.getLatestAlertDialog().dismiss();
                press(decor,"Копировать CSV отчёта");
                assertEquals(PairedExperimentsActivity.csv(run.snapshot),clipboard.getPrimaryClip().getItemAt(0).getText().toString());
                ShadowAlertDialog.getLatestAlertDialog().dismiss();
                press(decor,"Просмотреть раздачи");
                click(ShadowAlertDialog.getLatestAlertDialog(),0);
                waitFor(()->"Раздача 1".equals(Shadows.shadowOf(ShadowAlertDialog.getLatestAlertDialog()).getTitle().toString()));
                click(ShadowAlertDialog.getLatestAlertDialog(),0);
                assertTrue(ShadowAlertDialog.getLatestAlertDialog().getButton(AlertDialog.BUTTON_POSITIVE).performClick());
                Intent replay=startedActivity(activity);
                assertEquals(TableActivity.class.getName(),replay.getComponent().getClassName());
                TrainingScenario scenario=TrainingScenario.validate(new JSONObject(replay.getStringExtra(TrainingScenario.EXTRA)));
                assertTrue(scenario.hindsight);
                try(ActivityController<TableActivity> table=Robolectric.buildActivity(TableActivity.class,replay).setup()) {
                    assertFalse(table.get().competitive);
                    int from=table.get().moves().length;
                    assertEquals(scenario.cursor().length,from);
                    int[] moves=scenario.recorded();
                    for(int i=from;i<moves.length;i++) table.get().replayCard(moves[i]);
                    assertTrue(table.get().done());
                    assertEquals(9,table.get().moves().length);
                }

                press(decor,"Загрузить парную раздачу");
                ShadowActivity shadow=Shadows.shadowOf(activity);
                ShadowActivity.IntentForResult request=shadow.getNextStartedActivityForResult();
                assertEquals(Intent.ACTION_OPEN_DOCUMENT,request.intent.getAction());
                byte[] bytes=run.archive.deal(run.id,1).toString().getBytes(StandardCharsets.UTF_8);
                Uri uri=Uri.parse("content://experiment-tests/pair.json");
                Shadows.shadowOf(app().getContentResolver()).registerInputStream(uri,new ByteArrayInputStream(bytes));
                activity.onActivityResult(request.requestCode,Activity.RESULT_OK,new Intent().setData(uri));
                waitFor(()->"Раздача 2".equals(Shadows.shadowOf(ShadowAlertDialog.getLatestAlertDialog()).getTitle().toString()));
                assertFalse(run.archive.imported().isEmpty());
            }
        }
        assertEquals("competitive sentinel",app().getSharedPreferences(TableActivity.SESSION,0).getString("state",""));
    }

    @Test public void experimentFormRendersAndTheRunButtonIsReachableInBothOrientations() throws Exception {
        for(boolean portrait:new boolean[]{true,false}) {
            RuntimeEnvironment.setQualifiers(portrait?"w360dp-h800dp-port-mdpi":"w720dp-h360dp-land-mdpi");
            try(ActivityController<PairedExperimentsActivity> activity=Robolectric.buildActivity(PairedExperimentsActivity.class).setup()) {
                View decor=activity.get().getWindow().getDecorView();
                int w=portrait?360:720,h=portrait?800:360;
                size(decor,w,h);
                assertNotNull(find(decor,TextView.class,v->"Парные эксперименты".contentEquals(v.getText())));
                screenshot(decor,w,h,portrait?"paired-form-portrait":"paired-form-landscape");
                var button=find(decor,Button.class,v->"Запустить эксперимент".contentEquals(v.getText()));
                assertNotNull(button);
                assertTrue(button.getHeight()>0);
                ScrollView scroll=find(decor,ScrollView.class,v->true);
                assertNotNull(scroll);
                scroll.scrollTo(0,button.getBottom()-scroll.getHeight()+48);
                assertTrue(scroll.getScrollY()>0);
                screenshot(decor,w,h,portrait?"paired-budget-portrait":"paired-budget-landscape");
            }
        }
    }

    private static void waitFor(java.util.function.BooleanSupplier ready) throws InterruptedException {
        long end=System.nanoTime()+TimeUnit.SECONDS.toNanos(12);
        do{
            Shadows.shadowOf(Looper.getMainLooper()).idle();
            if(ready.getAsBoolean())return;
            Thread.sleep(15);
        }while(System.nanoTime()<end);
        fail("asynchronous experiment operation not observed");
    }

    private static Intent startedActivity(Activity activity) throws InterruptedException {
        Intent[] result={null};
        waitFor(()->(result[0]=Shadows.shadowOf(activity).getNextStartedActivity())!=null);
        return result[0];
    }

    private static void click(AlertDialog dialog,int item) {
        assertNotNull(dialog);
        var list=dialog.getListView();
        assertTrue(list.performItemClick(null,item,list.getAdapter().getItemId(item)));
    }

    private static <T extends View> T find(View node,Class<T> cls,Predicate<T> filter){
        if(cls.isInstance(node)&&filter.test(cls.cast(node)))return cls.cast(node);
        if(node instanceof ViewGroup){
            ViewGroup group=(ViewGroup)node;
            for(int i=0;i<group.getChildCount();i++){
                T child=find(group.getChildAt(i),cls,filter);
                if(child!=null)return child;
            }
        }
        return null;
    }

    private static void press(View root,String text) {
        Button button=find(root,Button.class,v->text.contentEquals(v.getText()));
        assertNotNull(text,button);
        assertTrue(button.isEnabled());
        assertTrue(button.performClick());
    }

    private static void size(View view,int width,int height) {
        view.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),View.MeasureSpec.makeMeasureSpec(height,View.MeasureSpec.EXACTLY));
        view.layout(0,0,width,height);
        Shadows.shadowOf(Looper.getMainLooper()).idle();
    }

    private static void screenshotBottom(View view,int width,int height,String name) throws Exception {
        size(view,width,height);
        ScrollView scroll=find(view,ScrollView.class,choice->true);
        TextView heading=find(view,TextView.class,choice->"Результат".contentEquals(choice.getText()));
        assertNotNull(heading);
        View pane=(View)heading.getParent();
        View stack=(View)pane.getParent();
        scroll.scrollTo(0,stack.getTop()+pane.getTop());
        screenshot(view,width,height,name);
    }

    private static void screenshot(View view,int width,int height,String name) throws Exception {
        Bitmap image=Bitmap.createBitmap(width,height,Bitmap.Config.ARGB_8888);
        try {
            view.draw(new Canvas(image));
            int different=0, sample=image.getPixel(1,1);
            for(int x=25;x<width;x+=23)for(int y=35;y<height;y+=19)if(image.getPixel(x,y)!=sample)different++;
            assertTrue("screen has visible controls",different>20);
            String folder=System.getenv("ATOMIC_EVIDENCE_DIR");
            if(folder!=null)try(FileOutputStream file=new FileOutputStream(new File(folder,name+".png"))){
                assertTrue(image.compress(Bitmap.CompressFormat.PNG,100,file));
            }
        } finally {image.recycle();}
    }

    private static String hash(String content) throws Exception {
        byte[] digest=MessageDigest.getInstance("SHA-256").digest(content.getBytes(StandardCharsets.UTF_8));
        StringBuilder chars=new StringBuilder();
        for(byte b:digest)chars.append(String.format(Locale.ROOT,"%02x",b&255));
        return chars.toString();
    }
}
