package org.preferanslab;

import static org.junit.Assert.*;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;

import java.io.FileOutputStream;
import java.nio.file.Path;
import java.util.concurrent.TimeUnit;
import java.util.function.Predicate;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageTenLayoutVerification {
    @Test public void bilingualFormsFitCompactPortraitWideLandscapeAndTabletAtLargeFont() throws Exception {
        render(HomeActivity.class,false,320,568,2.0f,"home-ru-compact");
        render(TrainingSetupActivity.class,true,320,568,2.0f,"training-en-compact");
        render(AutomaticExperimentsActivity.class,false,360,760,1.6f,"batch-ru-portrait");
        render(PairedExperimentsActivity.class,true,740,390,1.6f,"paired-en-landscape");
        render(PairedExperimentsActivity.class,false,900,1100,2.0f,"paired-ru-tablet");
        render(AutomaticExperimentsActivity.class,true,1024,760,2.0f,"batch-en-tablet");
    }

    private static void render(Class<? extends Activity> activity,boolean english,int width,int height,float scale,
                               String name) throws Exception {
        Context context=RuntimeEnvironment.getApplication();
        RuntimeEnvironment.setQualifiers("w"+width+"dp-h"+height+"dp-"+(width>height?"land":"port")+"-mdpi");
        LabUi.selectLanguage(context,english);
        try(ActivityController<? extends Activity> screen=Robolectric.buildActivity(activity).setup()) {
            Configuration config=new Configuration(screen.get().getResources().getConfiguration());
            config.fontScale=scale;
            screen.configurationChange(config);
            Activity instance=screen.get();
            assertEquals(scale,instance.getResources().getConfiguration().fontScale,0.01f);
            View root=instance.getWindow().getDecorView();
            ScrollView scroll=find(root,ScrollView.class,v->true);
            assertNotNull(scroll);
            root.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(height,View.MeasureSpec.EXACTLY));
            root.layout(0,0,width,height);
            assertTrue(scroll.getHeight()>0);
            View contents=scroll.getChildAt(0);
            assertTrue(contents.getHeight()>=scroll.getHeight());
            checkTextAndControls(contents,contents.getWidth());
            if(activity==TrainingSetupActivity.class) {
                assertNotNull(find(contents,Spinner.class,v->"Source".contentEquals(v.getContentDescription())));
            }
            if(activity==PairedExperimentsActivity.class) {
                String title=english?"Algorithm B · Candidate":"Алгоритм B · Кандидат";
                Spinner selection=find(contents,Spinner.class,v->title.contentEquals(v.getContentDescription()));
                assertNotNull(selection);
                assertNotNull(find(contents,TextView.class,v->v.getLabelFor()==selection.getId()));
            }
            if(activity==AutomaticExperimentsActivity.class) {
                String title=english?"Start experiment":"Начать эксперимент";
                assertNotNull(find(contents,Button.class,v->title.contentEquals(v.getText())));
            }
            photograph(root,width,height,name);
            if(contents.getHeight()>scroll.getHeight()) {
                scroll.scrollTo(0,contents.getHeight());
                assertTrue(scroll.getScrollY()>0);
                photograph(root,width,height,name+"-bottom");
            }
        } finally {
            LabUi.selectLanguage(context,false);
        }
    }

    private static void checkTextAndControls(View view,int width) {
        if(view.getVisibility()!=View.VISIBLE)return;
        if(view instanceof TextView && !(view instanceof EditText)) {
            TextView text=(TextView)view;
            if(text.getText().length()>0&&text.getWidth()>0&&text.getLayout()!=null) {
                int available=text.getHeight()-text.getCompoundPaddingTop()-text.getCompoundPaddingBottom();
                assertTrue("Vertically clipped "+text.getText(),text.getLayout().getHeight()<=available+2);
            }
        }
        if(view instanceof Button) {
            assertTrue("Unreachable action "+((Button)view).getText(),view.getWidth()>0&&view.getWidth()<=width);
            assertTrue("Small touch target: "+((Button)view).getText()+" · "+view.getHeight()+"px",view.getHeight()>=48);
        }
        if(view instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)view;
            for(int i=0;i<group.getChildCount();i++)checkTextAndControls(group.getChildAt(i),width);
        }
    }

    @Test public void experimentFormSurvivesRecreationWithoutLaunchingAWorker() {
        LabUi.selectLanguage(RuntimeEnvironment.getApplication(),true);
        try(ActivityController<AutomaticExperimentsActivity> screen=Robolectric.buildActivity(AutomaticExperimentsActivity.class).setup()) {
            View view=screen.get().getWindow().getDecorView();
            field(view,"Deals (1–10,000)").setText("17");
            field(view,"Deal seed").setText("-23456");
            Spinner policy=find(view,Spinner.class,v->"Policy for all three players".contentEquals(v.getContentDescription()));
            assertNotNull(policy);
            policy.setSelection(1);
            AutomaticExperiment.Worker before=AutomaticExperiment.current();
            screen.recreate();
            View restored=screen.get().getWindow().getDecorView();
            assertEquals("17",field(restored,"Deals (1–10,000)").getText().toString());
            assertEquals("-23456",field(restored,"Deal seed").getText().toString());
            Spinner restoredPolicy=find(restored,Spinner.class,v->"Policy for all three players".contentEquals(v.getContentDescription()));
            assertEquals(1,restoredPolicy.getSelectedItemPosition());
            assertSame(before,AutomaticExperiment.current());
        } finally {LabUi.selectLanguage(RuntimeEnvironment.getApplication(),false);}
    }

    @Test public void englishHomeRoutesToTheUnifiedStatisticsAndSettings() throws Exception {
        Context app=RuntimeEnvironment.getApplication();
        LabUi.selectLanguage(app,true);
        try(ActivityController<HomeActivity> route=Robolectric.buildActivity(HomeActivity.class).setup()) {
            View view=route.get().getWindow().getDecorView();
            Button stats=find(view,Button.class,v->"Statistics".contentEquals(v.getText()));
            assertNotNull(stats);
            assertTrue(stats.performClick());
            Intent intent=Shadows.shadowOf(route.get()).getNextStartedActivity();
            assertEquals(StatisticsActivity.class.getName(),intent.getComponent().getClassName());
            try(ActivityController<StatisticsActivity> screen=Robolectric.buildActivity(StatisticsActivity.class,intent).setup()) {
                View result=screen.get().getWindow().getDecorView();
                for(int n=0;n<100&&find(result,TextView.class,v->"Competitive table".contentEquals(v.getText()))==null;n++){
                    Shadows.shadowOf(Looper.getMainLooper()).idleFor(10,TimeUnit.MILLISECONDS);
                    Thread.sleep(5);
                }
                assertNotNull(find(result,TextView.class,v->"Competitive table".contentEquals(v.getText())));
                assertNotNull(find(result,TextView.class,v->"Training table".contentEquals(v.getText())));
                assertNotNull(find(result,TextView.class,v->"Laboratory".contentEquals(v.getText())));
                assertTrue(find(result,Button.class,v->"Copy statistics JSON".contentEquals(v.getText())).performClick());
                var clipboard=(android.content.ClipboardManager)screen.get().getSystemService(Context.CLIPBOARD_SERVICE);
                assertEquals(StatisticsSnapshot.SCHEMA,new org.json.JSONObject(
                        clipboard.getPrimaryClip().getItemAt(0).getText().toString()).getString("schema"));
            }
            assertTrue(find(view,Button.class,v->"Settings".contentEquals(v.getText())).performClick());
            assertNotNull(org.robolectric.shadows.ShadowAlertDialog.getLatestAlertDialog().findViewById(R.id.settings_scroll));
        } finally { LabUi.selectLanguage(app,false); }
    }

    private static EditText field(View root,String label) {
        EditText field=find(root,EditText.class,v->label.contentEquals(v.getContentDescription()));
        assertNotNull(label,field);
        return field;
    }

    private static void photograph(View root,int width,int height,String label) throws Exception {
        Bitmap bitmap=Bitmap.createBitmap(width,height,Bitmap.Config.ARGB_8888);
        try {
            root.draw(new Canvas(bitmap));
            String dir=System.getenv("ATOMIC_EVIDENCE_DIR");
            if(dir==null)dir=System.getenv("PREFERANS_WP10_EVIDENCE");
            if(dir!=null)try(FileOutputStream file=new FileOutputStream(Path.of(dir,"wp10-"+label+".png").toFile())){
                assertTrue(bitmap.compress(Bitmap.CompressFormat.PNG,100,file));
            }
        } finally {bitmap.recycle();}
    }

    private static <T extends View> T find(View node,Class<T> type,Predicate<T> predicate) {
        if(type.isInstance(node)&&predicate.test(type.cast(node)))return type.cast(node);
        if(node instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)node;
            for(int i=0;i<group.getChildCount();i++) {
                T match=find(group.getChildAt(i),type,predicate);
                if(match!=null)return match;
            }
        }
        return null;
    }
}
