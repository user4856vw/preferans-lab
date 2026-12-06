package org.preferanslab;

import org.junit.Test;
import static org.junit.Assert.*;
import java.util.*;

public class CardOrderTest {
    private static final List<int[]> SUIT_ORDERS=permutations();
    private static List<int[]> permutations(){
        List<int[]> result=new ArrayList<>();
        for(int a=0;a<4;a++)for(int b=0;b<4;b++)for(int c=0;c<4;c++)for(int d=0;d<4;d++)
            if(a!=b&&a!=c&&a!=d&&b!=c&&b!=d&&c!=d)result.add(new int[]{a,b,c,d});
        return result;
    }

    // Independent bucket-scan oracle: no comparator, sorting API, production
    // priority array or reuse of the production ordering implementation.
    private static List<Integer> reference(List<Integer> dealt,int[] suits,boolean grouped,int mode){
        List<Integer> out=new ArrayList<>();
        for(int group=0;group<(grouped?4:1);group++){
            int suit=grouped?suits[group]:-1;
            if(mode==2){
                for(int card:dealt)if(suit<0||card/8==suit)out.add(card);
            }else{
                for(int step=0;step<8;step++){
                    int rank=mode==0?step:7-step;
                    for(int card:dealt)
                        if((suit<0||card/8==suit)&&card%8==rank)out.add(card);
                }
            }
        }
        return out;
    }

    private static int verifyAllModes(List<Integer> hand){
        List<Integer> original=new ArrayList<>(hand);
        int comparisons=0;
        for(int[] suits:SUIT_ORDERS)for(boolean grouped:new boolean[]{false,true})for(int mode=0;mode<3;mode++){
            List<Integer> actual=CardOrder.sort(hand,suits,grouped,mode);
            List<Integer> expected=reference(original,suits,grouped,mode);
            if(!expected.equals(actual))
                fail("hand="+original+" suits="+Arrays.toString(suits)+" grouped="+grouped+" mode="+mode+" expected="+expected+" actual="+actual);
            assertEquals("Input mutated",original,hand);
            assertEquals("Card count changed",original.size(),actual.size());
            assertEquals("Missing/duplicate card",new HashSet<>(original),new HashSet<>(actual));
            assertEquals("Ordering not idempotent",actual,CardOrder.sort(actual,suits,grouped,mode));
            comparisons++;
        }
        return comparisons;
    }

    private static List<Integer> mixedHand(int target,int size,int variant){
        List<Integer> other=new ArrayList<>();
        if(variant<2){
            for(int i=0;i<32;i++)if(i!=target)other.add(i);
            Collections.shuffle(other,new Random(20261206L+target*997L+size*41L+variant));
        }else{
            // Same-suit-rich consecutive ranks and rank/suit-mixed cycles.
            // Both odd steps are bijections over the 32-card deck.
            int step=variant==2?1:9;
            for(int i=1;i<32;i++)other.add((target+i*step)%32);
        }
        List<Integer> hand=new ArrayList<>(other.subList(0,size-1));
        int index=variant==0?0:variant==1?size-1:variant==2?size/2:(target+size)%size;
        hand.add(index,target);
        assertEquals(size,hand.size());
        assertEquals(size,new HashSet<>(hand).size());
        return hand;
    }

    @Test public void allIdentitiesSizesPermutationsAndModes(){
        assertEquals(24,SUIT_ORDERS.size());
        int count=verifyAllModes(Collections.emptyList());
        // Four construction/order variants for each feasible target and
        // hand size. Not four distinct holdings when size=1.
        for(int target=0;target<32;target++)for(int size=1;size<=12;size++)
            for(int variant=0;variant<4;variant++)
                count+=verifyAllModes(mixedHand(target,size,variant));
        assertEquals(221328,count); // 32*12*4*24*2*3 + 24*2*3 empty-hand cases
    }

    @Test public void fullDeckStress(){
        List<Integer> deck=new ArrayList<>();
        for(int i=0;i<32;i++)deck.add(i);
        Collections.shuffle(deck,new Random(42));
        assertEquals(144,verifyAllModes(deck));
    }

    @Test public void everyOrderedTwoCardHolding(){
        int count=0;
        for(int first=0;first<32;first++)for(int second=0;second<32;second++)
            if(first!=second)count+=verifyAllModes(Arrays.asList(first,second));
        assertEquals(142848,count); // 32*31*24*2*3
    }

    @Test public void historicalSevenDiamondsRegression(){
        // Retain the old motivating example, with no production dependency.
        List<Integer> hand=Arrays.asList(17,23,1,16,30,3,22,10,8,24);
        assertEquals(144,verifyAllModes(hand));
    }
}
