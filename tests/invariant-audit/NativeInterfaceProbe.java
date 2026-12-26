package org.preferanslab;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;

/** Host JNI probe, no Android framework or replacement scoring code. */
class TableActivity {
    static native String profileStatePolicy(long seed,long analysis,int leader,int[] auction,
            long discarded,int declared,int[] defence,int[] history,int samples,
            boolean open,int action,int profile,int streak,int[] mountain,int policy,boolean fullOpen);
}
public final class NativeInterfaceProbe {
    public static void main(String[] args) throws Exception {
        System.load(Path.of(args[0]).toAbsolutePath().toString());
        for(String row:Files.readAllLines(Path.of(args[1]))) {
            String[] parts=row.trim().split("\\s+");
            if(parts.length!=36)throw new AssertionError("incorrect fixture length");
            int[] values=Arrays.stream(parts).mapToInt(Integer::parseInt).toArray();
            int[] mountain=Arrays.copyOfRange(values,3,6),history=Arrays.copyOfRange(values,6,36);
            System.out.println(TableActivity.profileStatePolicy(values[0],123,values[1],new int[]{-1,-1,-1},
                0,-1,new int[0],history,8,false,0,2,values[2],mountain,2,false));
        }
    }
}
