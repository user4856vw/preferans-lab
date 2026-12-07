package org.preferanslab;
import org.junit.Test;
import static org.junit.Assert.*;

public class PoolLedgerTest {
    PoolLedger.Entry e(int[] p,int[] m,int[][] w){return new PoolLedger.Entry(p,m,w);}
    PoolLedger.Entry e(int[] p,int[] m){return e(p,m,new int[3][3]);}
    @Test public void helpAndTie(){
        PoolLedger.Applied a=PoolLedger.apply(0,11,0,e(new int[]{10,8,8},new int[3]),e(new int[]{2,0,0},new int[3]));
        assertArrayEquals(new int[]{11,9,8},a.after.pool);
        assertEquals(1,a.help[0][1]);assertEquals(10,a.after.whists[0][1]);assertFalse(PoolLedger.closed(0,11,a.after.pool));
        assertArrayEquals(new int[]{1,1,0},a.delta.pool);
    }
    @Test public void splitHelpAndLastSurplus(){
        for(int profile:new int[]{0,1}){
            PoolLedger.Entry before=e(new int[]{10,9,8},new int[]{1,2,3});
            PoolLedger.Applied a=PoolLedger.apply(profile,10,0,before,e(new int[]{10,0,0},new int[3]));
            assertArrayEquals(new int[]{10,10,10},a.after.pool);assertArrayEquals(new int[]{-6,2,3},a.after.mountain);
            assertEquals(1,a.help[0][1]);assertEquals(2,a.help[0][2]);assertEquals(7,a.surplus[0]);
            assertEquals(10,a.after.whists[0][1]);assertEquals(20,a.after.whists[0][2]);assertTrue(PoolLedger.closed(profile,10,a.after.pool));
            assertArrayEquals(new int[]{10,9,8},before.pool);
            try{PoolLedger.apply(profile,10,0,a.after,e(new int[]{2,0,0},new int[3]));fail("accepted after closure");}catch(IllegalStateException expected){}
        }
    }
    @Test public void leningradSourceExample(){
        PoolLedger.Entry a=e(new int[]{18,20,26},new int[]{30,40,50});
        assertTrue(PoolLedger.closed(2,20,a.pool));assertFalse(PoolLedger.closed(2,22,a.pool));
        assertArrayEquals(new long[]{100,-80,-20},PoolLedger.calculate(2,a).total3);
        PoolLedger.Applied b=PoolLedger.apply(2,20,0,e(new int[]{18,20,18},new int[]{30,40,50}),e(new int[]{0,0,8},new int[3]));
        assertArrayEquals(a.pool,b.after.pool);assertEquals(0,b.help[2][0]);assertTrue(PoolLedger.closed(2,20,b.after.pool));
    }
    @Test public void publishedSochiExample(){
        int[][] w={{0,24,30},{6,0,32},{88,12,0}};
        assertArrayEquals(new long[]{210,-24,-186},PoolLedger.calculate(0,e(new int[]{20,20,20},new int[]{12,24,33},w)).total3);
    }
    @Test public void exactFractionsAndAmnesty(){
        PoolLedger.Result a=PoolLedger.calculate(2,e(new int[]{2,0,0},new int[3]));
        assertArrayEquals(new long[]{80,-40,-40},a.total3);
        assertEquals("+26 2/3",PoolLedger.exact(80));assertEquals("−13 1/3",PoolLedger.exact(-40));
        assertArrayEquals(a.total3,PoolLedger.calculate(2,e(new int[]{9,7,7},new int[]{12,12,12})).total3);
        for(int i=0;i<3;i++)for(int k=0;k<3;k++)assertEquals(a.pair3[i][k],-a.pair3[k][i]);
    }
    @Test public void randomizedLedgerConservation(){
        java.util.Random rng=new java.util.Random(20261207);
        for(int profile=0;profile<3;profile++)for(int trial=0;trial<500;trial++){
            PoolLedger.Entry a=PoolLedger.Entry.zero();int target=1+rng.nextInt(50),first=trial%3,n=0;
            while(!PoolLedger.closed(profile,target,a.pool)){
                int seat=rng.nextInt(3),other=(seat+1)%3;int[] p=new int[3],m=new int[3];int[][] w=new int[3][3];
                p[seat]=1+rng.nextInt(10);m[other]=rng.nextInt(8);w[other][seat]=rng.nextInt(21);
                PoolLedger.Applied b=PoolLedger.apply(profile,target,first,a,e(p,m,w));
                long transfer=0;
                for(int i=0;i<3;i++){
                    assertEquals(b.after.pool[i],a.pool[i]+b.delta.pool[i]);assertEquals(b.after.mountain[i],a.mountain[i]+b.delta.mountain[i]);
                    transfer+=b.surplus[i];for(int k=0;k<3;k++)assertEquals(b.after.whists[i][k],a.whists[i][k]+b.delta.whists[i][k]);
                }
                assertEquals(PoolLedger.sum(p),PoolLedger.sum(b.delta.pool)+transfer);
                assertEquals(0,java.util.Arrays.stream(PoolLedger.calculate(profile,b.after).total3).sum());
                a=b.after;first=(first+1)%3;assertTrue(++n<=3*target);
            }
        }
    }
    @Test public void migration(){
        assertEquals(20,PoolLedger.migrationTarget(0,new int[]{3,12,0}));
        assertEquals(32,PoolLedger.migrationTarget(1,new int[]{31,2,12}));
        assertEquals(22,PoolLedger.migrationTarget(2,new int[]{18,20,26}));
    }
}
