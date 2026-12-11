package org.preferanslab;

import java.util.Random;

/** Standalone regression test; no Android runtime required. */
public final class EquivalentCardsTest {
    static long mask(int... cards) {
        long m=0; for(int c:cards)m|=1L<<c; return m;
    }
    static void check(boolean ok) { if(!ok)throw new AssertionError(); }
    public static void main(String[] args) {
        long pair=mask(1,3);
        check(EquivalentCards.eligible(mask(0,1,2),mask(0,1,2),0,0));
        check(!EquivalentCards.eligible(pair,pair,0,0));
        check(EquivalentCards.eligible(pair,pair,mask(2),0));
        check(!EquivalentCards.eligible(pair,pair,0,mask(2)));
        check(EquivalentCards.eligible(pair,pair|mask(2),0,mask(0)));
        check(!EquivalentCards.eligible(pair,pair,mask(2),mask(2)));
        check(!EquivalentCards.eligible(pair,pair,mask(32),0));
        check(!EquivalentCards.eligible(mask(1,2,4),mask(1,2,4),0,0));
        check(!EquivalentCards.eligible(mask(7,8),mask(7,8),0,0));
        check(!EquivalentCards.eligible(mask(1),mask(1),0,0));
        check(!EquivalentCards.eligible(pair,mask(1),mask(2),0));
        check(EquivalentCards.eligible(mask(29,31),mask(29,31),mask(30),0));
        Random a=new Random(42),b=new Random(42);
        int count=0;
        for(int i=0;i<10000;i++){
            int c=EquivalentCards.choose(pair,pair,mask(2),0,a.nextLong());
            check(c==1||c==3);
            check(c==EquivalentCards.choose(pair,pair,mask(2),0,b.nextLong()));
            if(c==1)count++;
        }
        check(count>4700&&count<5300);
        int positionCount=0;
        for(long seed=0;seed<10000;seed++){
            int card=EquivalentCards.choose(pair,pair,mask(2),mask(0),seed);
            check(card==1||card==3);
            check(card==EquivalentCards.choose(pair,pair,mask(2),mask(0),seed));
            if(card==1)positionCount++;
        }
        check(positionCount>4700&&positionCount<5300);
        check(EquivalentCards.choose(pair,pair,0,0,a.nextLong())==-1);
        long mixed=mask(1,2,7);
        check(EquivalentCards.selectedClass(1,mixed,mixed,0,0)==mask(1,2));
        check(EquivalentCards.selectedClass(2,mixed,mixed,0,0)==mask(1,2));
        check(EquivalentCards.selectedClass(7,mixed,mixed,0,0)==mask(7));
        check(EquivalentCards.choose(mixed,mixed,0,0,42)==-1);
        check(EquivalentCards.selectedClass(1,mask(1,2,9,10),mask(1,2,9,10),0,0)==mask(1,2));
        int high=0;
        for(long seed=0;seed<10000;seed++){
            int x=EquivalentCards.chooseSelected(1,mixed,mixed,0,0,seed);
            check(x==1||x==2);
            check(x==EquivalentCards.chooseSelected(2,mixed,mixed,0,0,seed));
            check(EquivalentCards.chooseSelected(7,mixed,mixed,0,0,seed)==7);
            if(x==1)high++;
        }
        check(high>4700&&high<5300);
        check(EquivalentCards.chooseSelected(0,mixed,mixed,0,0,42)==-1);
        for(int n=3;n<=8;n++){
            long group=(1L<<n)-1;
            int[] counts=new int[n];
            for(long seed=0;seed<24000;seed++){
                int x=EquivalentCards.choose(group,group,0,0,seed);
                check(x>=0&&x<n);
                counts[x]++;
                for(int tap=0;tap<n;tap++)
                    check(EquivalentCards.chooseSelected(tap,group,group,0,0,seed)==x);
            }
            for(int countN:counts)check(Math.abs(countN-24000.0/n)<0.06*24000/n);
            System.out.println("class size="+n+" counts="+java.util.Arrays.toString(counts));
        }
        System.out.println("EquivalentCards regression PASS; selected class K/Q count="+high+"/10000");
    }
}
