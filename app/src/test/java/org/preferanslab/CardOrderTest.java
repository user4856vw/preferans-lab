package org.preferanslab;
import org.junit.Test;
import static org.junit.Assert.*;
import java.util.*;
public class CardOrderTest {
 @Test public void allPermutationsAndModes(){
    List<Integer> shuffled=new ArrayList<>();for(int i=0;i<32;i++)shuffled.add(i);Collections.shuffle(shuffled,new Random(42));
    int count=0;
    for(int a=0;a<4;a++)for(int b=0;b<4;b++)for(int c=0;c<4;c++)for(int d=0;d<4;d++)if(a!=b&&a!=c&&a!=d&&b!=c&&b!=d&&c!=d){
      count++;int[] suits={a,b,c,d};
      for(boolean grouped:new boolean[]{false,true})for(int rank=0;rank<3;rank++){
        List<Integer> sorted=CardOrder.sort(shuffled,suits,grouped,rank);
        assertEquals(32,sorted.size());assertEquals(new HashSet<>(shuffled),new HashSet<>(sorted));
        assertEquals(sorted,CardOrder.sort(sorted,suits,grouped,rank));
        if(grouped)for(int i=0;i<32;i++)assertEquals(suits[i/8],sorted.get(i)/8);
        if(rank<2)for(int i=1;i<32;i++)if(!grouped||i%8!=0){int x=sorted.get(i-1)%8,y=sorted.get(i)%8;assertTrue(rank==0?x<=y:x>=y);}
        if(rank==2){if(!grouped)assertEquals(shuffled,sorted);else for(int s:suits){List<Integer> orig=new ArrayList<>(),after=new ArrayList<>();for(int x:shuffled)if(x/8==s)orig.add(x);for(int x:sorted)if(x/8==s)after.add(x);assertEquals(orig,after);}}
      }
    }assertEquals(24,count);
 }
 @Test public void sevenDiamondsMixedHandsAndEveryPermutation(){
    Random rng=new Random(20261202);
    for(int count:new int[]{1,2,7,10,12,32})for(int trial=0;trial<32;trial++){
      List<Integer> hand=new ArrayList<>();for(int i=0;i<32;i++)if(i!=23)hand.add(i);
      Collections.shuffle(hand,rng);hand=new ArrayList<>(hand.subList(0,count-1));hand.add(23);Collections.shuffle(hand,rng);
      for(int a=0;a<4;a++)for(int b=0;b<4;b++)for(int c=0;c<4;c++)for(int d=0;d<4;d++)if(a!=b&&a!=c&&a!=d&&b!=c&&b!=d&&c!=d){
        int[] suits={a,b,c,d};
        for(int mode=0;mode<3;mode++){
          ArrayList<Integer> expected=new ArrayList<>();
          for(int suit:suits){
            ArrayList<Integer> group=new ArrayList<>();
            for(int x:hand)if(x/8==suit)group.add(x);
            if(mode==0)Collections.sort(group);else if(mode==1)group.sort(Collections.reverseOrder());
            expected.addAll(group);
          }
          assertEquals(expected,CardOrder.sort(hand,suits,true,mode));
        }
      }
    }
 }
}
