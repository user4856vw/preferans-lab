package org.preferanslab;

import java.util.Arrays;

/** Three-player closure policy. Native settlement supplies raw deal entries.
 * All calculated whists are represented exactly as integer thirds. */
final class PoolLedger {
    static final int VERSION=1, DEFAULT_TARGET=20, SOCHI=0, ROSTOV=1, LENINGRAD=2;
    static final int HILL_RATE=10, HELP_RATE=10;
    static final class Entry {
        final int[] pool,mountain; final int[][] whists;
        Entry(int[] p,int[] m,int[][] w){
            if(p.length!=3||m.length!=3||w.length!=3)throw new IllegalArgumentException("three seats required");
            pool=p.clone();mountain=m.clone();whists=new int[3][];
            for(int i=0;i<3;i++){
                if(w[i].length!=3||w[i][i]!=0||p[i]<0)throw new IllegalArgumentException("invalid entry");
                whists[i]=w[i].clone();
                for(int v:whists[i])if(v<0)throw new IllegalArgumentException("negative whists");
            }
        }
        static Entry zero(){return new Entry(new int[3],new int[3],new int[3][3]);}
    }
    static final class Applied {
        final Entry after,delta;final int[][] help;final int[] surplus;
        Applied(Entry a,Entry d,int[][] h,int[] s){after=a;delta=d;help=h;surplus=s;}
    }
    static void validate(int profile,int target){
        if(profile<0||profile>2||target<1||target>1000000)throw new IllegalArgumentException("invalid agreement");
    }
    static int poolRate(int profile){return profile==LENINGRAD?20:10;}
    static long sum(int[] a){long s=0;for(int x:a)s+=x;return s;}
    static boolean closed(int profile,int target,int[] p){
        validate(profile,target);
        return profile==LENINGRAD?sum(p)>=3L*target:p[0]>=target&&p[1]>=target&&p[2]>=target;
    }
    static int migrationTarget(int profile,int[] p){
        long min=profile==LENINGRAD?sum(p)/3+1:Math.max(p[0],Math.max(p[1],p[2]))+1L;
        int target=Math.toIntExact(Math.max(DEFAULT_TARGET,min));validate(profile,target);return target;
    }
    static Applied apply(int profile,int target,int first,Entry before,Entry raw){
        validate(profile,target);
        if(first<0||first>2||closed(profile,target,before.pool))throw new IllegalStateException("closed pool or invalid first hand");
        int[] p=before.pool.clone(),m=before.mountain.clone();
        int[][] w=new int[3][3],help=new int[3][3];int[] surplus=new int[3];
        for(int i=0;i<3;i++){
            if(before.mountain[i]<0||profile!=LENINGRAD&&p[i]>target)throw new IllegalArgumentException("invalid open ledger");
            m[i]=Math.addExact(m[i],raw.mountain[i]);
            if(m[i]<0)throw new IllegalArgumentException("negative open mountain");
            for(int k=0;k<3;k++)w[i][k]=Math.addExact(before.whists[i][k],raw.whists[i][k]);
        }
        // Multi-award passout: first-hand clockwise order. Ties in help:
        // clockwise from the award owner, among all open opponents.
        for(int n=0;n<3;n++){
            int i=(first+n)%3,remaining=raw.pool[i];
            if(profile==LENINGRAD){p[i]=Math.addExact(p[i],remaining);continue;}
            int own=Math.min(remaining,target-p[i]);p[i]+=own;remaining-=own;
            while(remaining>0){
                int recipient=-1;
                for(int step=1;step<3;step++){
                    int k=(i+step)%3;
                    if(p[k]<target&&(recipient<0||p[k]>p[recipient]))recipient=k;
                }
                if(recipient<0){
                    surplus[i]=remaining;m[i]=Math.subtractExact(m[i],remaining);break;
                }
                int points=Math.min(remaining,target-p[recipient]);p[recipient]+=points;remaining-=points;
                help[i][recipient]+=points;
                w[i][recipient]=Math.addExact(w[i][recipient],Math.multiplyExact(HELP_RATE,points));
            }
        }
        int[] dp=new int[3],dm=new int[3];int[][] dw=new int[3][3];
        for(int i=0;i<3;i++){
            dp[i]=p[i]-before.pool[i];dm[i]=Math.subtractExact(m[i],before.mountain[i]);
            for(int k=0;k<3;k++)dw[i][k]=w[i][k]-before.whists[i][k];
        }
        return new Applied(new Entry(p,m,w),new Entry(dp,dm,dw),help,surplus);
    }
    static final class Result {
        final long[] pool3=new long[3],mountain3=new long[3],direct3=new long[3],total3=new long[3];
        final long[][] pair3=new long[3][3];
    }
    static Result calculate(int profile,Entry l){
        validate(profile,1);Result r=new Result();long p=sum(l.pool),m=sum(l.mountain);
        for(int i=0;i<3;i++){
            r.pool3[i]=poolRate(profile)*(3L*l.pool[i]-p);
            r.mountain3[i]=HILL_RATE*(m-3L*l.mountain[i]);
            for(int k=0;k<3;k++){
                long net=(long)l.whists[i][k]-l.whists[k][i];
                r.direct3[i]+=3*net;
                r.pair3[i][k]=poolRate(profile)*((long)l.pool[i]-l.pool[k])
                    -HILL_RATE*((long)l.mountain[i]-l.mountain[k])+3*net;
            }
            r.total3[i]=r.pool3[i]+r.mountain3[i]+r.direct3[i];
            if(Arrays.stream(r.pair3[i]).sum()!=r.total3[i])throw new AssertionError("pair mismatch");
        }
        if(Arrays.stream(r.total3).sum()!=0)throw new AssertionError("nonzero settlement");
        return r;
    }
    static String exact(long thirds){
        long a=Math.abs(thirds),whole=a/3,rem=a%3;
        return (thirds<0?"−":thirds>0?"+":"")+(rem==0?Long.toString(whole):whole==0?rem+"/3":whole+" "+rem+"/3");
    }
}
