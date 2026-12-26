package org.preferanslab;

import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Arrays;

public final class RawSettlementChecks {
    private static void require(boolean good,String message){if(!good)throw new AssertionError(message);}
    private static void rejected(Runnable action){try{action.run();}catch(IllegalArgumentException expected){return;}throw new AssertionError("invalid score accepted");}
    private static int[][] award(int[] mountain,int[] pool){return new int[][]{pool,mountain,new int[3],new int[3],new int[3]};}
    private static void check(int[][] delta,int[] prior,int[] tricks){
        RawSettlement.validate(delta,2,-1,-1,false,tricks,prior);
    }
    public static void main(String[] args)throws Exception{
        int cases=0;
        for(int price:new int[]{2,4,6})for(int prior=0;prior<=8;prior++)for(int seat=0;seat<3;seat++){
            int[][] balance=new int[5][3];balance[1][seat]=prior;
            int[] tricks=new int[]{5,5,5};tricks[seat]=0;
            int[] heap=new int[]{5*price,5*price,5*price};heap[seat]=-Math.min(price,prior);
            int[] pool=new int[3];pool[seat]=price+heap[seat];
            int[][] delta=award(heap,pool);
            check(delta,balance[1],tricks);
            int[][] next=RawSettlement.added(balance,delta);
            require(next[1][seat]==Math.max(0,prior-price)&&balance[1][seat]==prior,"credit not atomic");
            require(next[0][seat]==Math.max(0,price-prior),"pool remainder mismatch");
            if(prior>0){
                rejected(()->RawSettlement.validate(delta,0,-1,-1,false,tricks,balance[1]));
                rejected(()->RawSettlement.validate(delta,1,-1,-1,false,tricks,balance[1]));
                rejected(()->RawSettlement.validate(delta,2,0,0,false,tricks,balance[1]));
                rejected(()->RawSettlement.validate(delta,2,-1,-1,true,tricks,balance[1]));
                int[][] wrong=award(heap.clone(),pool.clone());
                wrong[1][seat]=0;wrong[0][seat]=price;
                rejected(()->check(wrong,balance[1],tricks));
            }
            cases++;
        }
        int[][] raw=award(new int[]{-6,60,-6},new int[3]);
        int[][] balance=new int[5][3];balance[1]=new int[]{248,236,296};
        check(raw,balance[1],new int[]{0,10,0});
        require(Arrays.equals(RawSettlement.added(balance,raw)[1],new int[]{242,296,290}),"original passout regression");
        rejected(()->check(raw,new int[]{5,236,296},new int[]{0,10,0}));
        rejected(()->RawSettlement.added(new int[5][3],raw));
        int[][] overflow=new int[5][3];overflow[1][1]=Integer.MAX_VALUE;
        rejected(()->RawSettlement.added(overflow,award(new int[]{0,1,0},new int[3])));
        require(overflow[1][1]==Integer.MAX_VALUE,"overflow mutated old balance");
        rejected(()->check(award(new int[]{-7,60,-6},new int[3]),balance[1],new int[]{0,10,0}));
        rejected(()->check(award(new int[]{-5,60,-6},new int[3]),balance[1],new int[]{0,10,0}));
        RawSettlement.validate(raw,2,-1,-1,false,null,balance[1]);
        RawSettlement.validate(raw,2,-1,-1,false,null,null);
        require("-6".equals(RawSettlement.signed(-6))&&"+60".equals(RawSettlement.signed(60))&&"+0".equals(RawSettlement.signed(0)),"display sign");
        // Every raw entry from the actual JNI replay, not reconstructed awards.
        int[][] actual=new int[5][3];int rounds=0;
        for(String row:Files.readAllLines(Paths.get(args[0]))){
            int[] v=Arrays.stream(row.split(" ")).mapToInt(Integer::parseInt).toArray();
            require(v.length==21,"JNI score row length");
            int[] prior=Arrays.copyOfRange(v,0,3),tricks=Arrays.copyOfRange(v,3,6);
            require(Arrays.equals(actual[1],prior),"JNI history prior mismatch");
            int[][] delta=new int[5][3];for(int i=0;i<5;i++)System.arraycopy(v,6+i*3,delta[i],0,3);
            check(delta,actual[1],tricks);actual=RawSettlement.added(actual,delta);rounds++;
        }
        require(rounds==15&&Arrays.equals(actual[1],new int[]{242,296,290}),"full signed sequence");
        System.out.println("PASS signed scoring: "+cases+" credit boundary cases, negative/overflow checks and "+rounds+" real JNI rounds; cumulative="+Arrays.toString(actual[1]));
    }
}
