package org.preferanslab;

import java.util.Arrays;

/** Dependency-free regression, also invoked by the graphical host verification. */
public final class TrainingCardEditorChecks {
    private TrainingCardEditorChecks() {}
    private static void require(boolean value,String detail){
        if(!value)throw new AssertionError(detail);
    }
    private static String name(int card){
        return ""+"SHDC".charAt(card/8)+"AKQJT987".charAt(card%8);
    }
    public static void run(){
        int cases=0;
        for(int card=0;card<32;card++)for(int owner=0;owner<8;owner++){
            String[] fields=new String[8];Arrays.fill(fields,"");
            fields[owner]=name(card);
            TrainingCardEditor.Inspection single=new TrainingCardEditor.Inspection(fields);
            require(single.valid(),"single owner");
            require(single.masks[owner]==(1L<<card),"card mask");
            for(int other=0;other<8;other++)if(other!=owner){
                long occupied=single.elsewhere(other);
                require(!TrainingCardEditor.toggleEnabled(occupied,card,false),"duplicate available: "+card+"/"+owner+"/"+other);
                require(TrainingCardEditor.toggleEnabled(occupied,card,true),"conflict cannot be removed");
                require(TrainingCardEditor.toggleEnabled(single.elsewhere(owner),card,true),"owner cannot remove");
                require(TrainingCardEditor.toggleEnabled(occupied,(card+1)%32,false),"free card unavailable");
                fields[other]=name(card);
                TrainingCardEditor.Inspection duplicate=new TrainingCardEditor.Inspection(fields);
                require(!duplicate.valid(),"duplicate accepted");
                require(duplicate.conflicts(owner)==(1L<<card)&&duplicate.conflicts(other)==(1L<<card),"missing conflict");
                fields[owner]="";
                TrainingCardEditor.Inspection moved=new TrainingCardEditor.Inspection(fields);
                require(moved.valid()&&TrainingCardEditor.toggleEnabled(moved.elsewhere(other),card,true),"move failed");
                fields[other]="";fields[owner]=name(card);
                cases++;
            }
        }
        TrainingCardEditor.Inspection invalid=new TrainingCardEditor.Inspection(new String[]{"sa XX c7","SA",""});
        require(!invalid.valid()&&invalid.malformed[0],"invalid token accepted");
        require(invalid.conflicts(1)==1L,"valid card lost in malformed field");
        require(!TrainingCardEditor.toggleEnabled(invalid.elsewhere(2),31,false),"last card not reserved");
        invalid=new TrainingCardEditor.Inspection(new String[]{"SA SA",""});
        require(!invalid.valid()&&invalid.malformed[0]&&invalid.masks[0]==1L,"in-field duplicate accepted");
        require(Arrays.equals(TrainingCardEditor.cards("c7 SA hK"),new int[]{31,0,9}),"ordered parser");
        require(cases==1792,"regression coverage");
        System.out.println("Card editor: "+cases+" ordered card/owner pairs + malformed and order checks passed");
    }
    public static void main(String[] args){run();}
}
