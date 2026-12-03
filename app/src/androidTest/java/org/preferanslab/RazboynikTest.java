package org.preferanslab;
import android.app.Activity;
import android.content.Intent;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.json.*;
import org.junit.Test;
import org.junit.runner.RunWith;
import static org.junit.Assert.*;
@RunWith(AndroidJUnit4.class)
public class RazboynikTest {
    @Test public void programmeAndPreview() throws Exception {
        for(int f=0;f<3;f++){
            JSONObject a=new JSONObject(RazboynikActivity.programmeNative(f,0,-1));
            JSONArray counts=a.getJSONArray("remaining"), choices=a.getJSONArray("choices");
            assertEquals(f==0?3:2,counts.length());
            assertEquals(f==2?26:10,choices.length());
            for(int p=0;p<counts.length();p++){
                int sum=0;JSONArray row=counts.getJSONArray(p);for(int i=0;i<26;i++)sum+=row.getInt(i);
                assertEquals(f==2?30:10,sum);
            }
            int slot=choices.getInt(0);
            JSONObject reserved=new JSONObject(RazboynikActivity.programmeNative(f,0,slot));
            assertEquals(slot,reserved.getInt("reserved"));
            assertEquals(counts.toString(),reserved.getJSONArray("remaining").toString());
            assertEquals(f==0?0:1,a.getInt("declarer"));
        }
        try{RazboynikActivity.programmeNative(0,0,-2);fail("invalid slot accepted");}catch(IllegalArgumentException expected){}
        Activity a=InstrumentationRegistry.getInstrumentation().startActivitySync(new Intent(InstrumentationRegistry.getInstrumentation().getTargetContext(),RazboynikActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        try{
            InstrumentationRegistry.getInstrumentation().waitForIdleSync();
            assertTrue(a instanceof RazboynikActivity);
            RazboynikActivity screen=(RazboynikActivity)a;
            InstrumentationRegistry.getInstrumentation().runOnMainSync(()->{screen.format=2;screen.slot=15;screen.render();assertTrue(screen.content.getChildCount()>=26);});
        }finally{InstrumentationRegistry.getInstrumentation().runOnMainSync(a::finish);}
    }
}
