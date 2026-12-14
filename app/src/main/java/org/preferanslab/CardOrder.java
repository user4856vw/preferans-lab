package org.preferanslab;
import java.util.*;
/** Stable ordering; suit and rank order are independent. IDs remain engine IDs. */
final class CardOrder {
    static String label(int card) {
        return "AKQJT987".substring(card%8,card%8+1)+"♠♥♦♣".substring(card/8,card/8+1);
    }

    static ArrayList<Integer> sort(List<Integer> dealt,int[] suits,boolean grouped,int rankMode){
        if(suits.length!=4||rankMode<0||rankMode>2)throw new IllegalArgumentException("Invalid sort mode");
        int[] priority=new int[4];boolean[] seen=new boolean[4];
        for(int i=0;i<4;i++){int s=suits[i];if(s<0||s>=4||seen[s])throw new IllegalArgumentException("Invalid suit permutation");seen[s]=true;priority[s]=i;}
        ArrayList<Integer> a=new ArrayList<>(dealt);
        // Java's List.sort is stable: equal keys retain the actual deal order.
        a.sort((x,y)->{
            if(grouped){int k=Integer.compare(priority[x/8],priority[y/8]);if(k!=0)return k;}
            return rankMode==2?0:rankMode==1?Integer.compare(y%8,x%8):Integer.compare(x%8,y%8);
        });return a;
    }
}
