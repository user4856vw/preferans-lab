package org.preferanslab;

import android.util.Log;
import androidx.test.runner.AndroidJUnitRunner;
import java.io.FileInputStream;
import java.security.MessageDigest;
import java.util.Locale;

/** Identify the actual installed target APK once in every instrumentation process. */
public final class ApkProofRunner extends AndroidJUnitRunner {
    @Override public void onStart(){
        try{
            MessageDigest digest=MessageDigest.getInstance("SHA-256");
            try(FileInputStream in=new FileInputStream(getTargetContext().getApplicationInfo().sourceDir)){
                byte[] buffer=new byte[65536];
                int n;
                while((n=in.read(buffer))!=-1)digest.update(buffer,0,n);
            }
            StringBuilder hex=new StringBuilder(64);
            for(byte b:digest.digest())hex.append(String.format(Locale.ROOT,"%02x",b&255));
            Log.i("PreferansApkProof","installed-sha256="+hex);
        }catch(Exception e){throw new AssertionError("Unable to identify installed target APK",e);}
        super.onStart();
    }
}
