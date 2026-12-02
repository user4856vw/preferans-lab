package org.preferanslab;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.BitmapFactory;
import android.graphics.drawable.AdaptiveIconDrawable;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.runner.RunWith;
import java.io.InputStream;
import java.security.MessageDigest;
import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class MascotTest {
    @Test public void actualPackagedArtAndLauncher() throws Exception {
        Context c=InstrumentationRegistry.getInstrumentation().getTargetContext();
        assertEquals(R.mipmap.ic_launcher,c.getApplicationInfo().icon);
        assertTrue(c.getPackageManager().getApplicationIcon(c.getPackageName()) instanceof AdaptiveIconDrawable);
        try(InputStream in=c.getAssets().open("about_professor.webp")){
            BitmapFactory.Options opts=new BitmapFactory.Options();opts.inJustDecodeBounds=true;
            BitmapFactory.decodeStream(in,null,opts);assertEquals(320,opts.outWidth);assertEquals(320,opts.outHeight);
        }
        try(InputStream in=c.getAssets().open("about_professor.webp")){
            MessageDigest git=MessageDigest.getInstance("SHA-1");
            byte[] data=new byte[13932];int n=0,k;
            while(n<data.length&&(k=in.read(data,n,data.length-n))>0)n+=k;
            assertEquals(13932,n);assertEquals(-1,in.read());
            git.update("blob 13932\0".getBytes(java.nio.charset.StandardCharsets.UTF_8));git.update(data);
            StringBuilder hex=new StringBuilder();for(byte v:git.digest())hex.append(String.format(java.util.Locale.ROOT,"%02x",v&255));
            assertEquals("af1adbd29cb7f1cee628e001e0f3ea12d8a2490e",hex.toString());
        }
        Activity a=InstrumentationRegistry.getInstrumentation().startActivitySync(new Intent(c,AboutActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
        try{
            InstrumentationRegistry.getInstrumentation().waitForIdleSync();
            assertTrue(a instanceof AboutActivity);
        }finally{InstrumentationRegistry.getInstrumentation().runOnMainSync(a::finish);}
    }
}