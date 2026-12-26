package org.preferanslab;

import java.util.Arrays;

public final class TrainingEditorDraftChecks {
    private static void require(boolean good,String message){if(!good)throw new AssertionError(message);}
    private static String[] blank(){String[] a=new String[8];Arrays.fill(a,"");return a;}
    private static String cards(int start,int count){
        StringBuilder b=new StringBuilder();for(int c=start;c<start+count;c++){
            if(b.length()>0)b.append(' ');
            b.append("SHDC".charAt(c/8)).append("AKQJT987".charAt(c%8));
        }return b.toString();
    }
    private static TrainingEditorDraft draft(String[] cards,String history,boolean auction,int mode){
        return new TrainingEditorDraft(cards,history,auction,mode,0,0,0,0,-1,
            new String[]{"0","0","0"},new String[]{"","",""});
    }
    public static void main(String[] args){
        int tested=0;
        // Every phase and field: at/above capacity, selector availability,
        // deselection from an invalid draft, and immediate text errors.
        for(int mode:new int[]{-1,4,5})for(boolean auction:new boolean[]{false,true}){
            for(int field=0;field<9;field++){
                TrainingEditorDraft base=draft(blank(),"",auction,mode);
                int[] expected={10,10,10,auction?0:2,auction?0:30,auction||mode==-1?0:29,
                    auction||mode==-1?0:2,auction||mode==-1?2:0,auction?0:30};
                int max=expected[field];
                require(base.limit[field]==max,"incorrect independent field capacity");
                for(int n:new int[]{Math.max(0,max-1),max,Math.min(32,max+1)}){
                    String[] a=blank();String h="";
                    if(field==8)h=cards(0,n);else a[field]=cards(0,n);
                    TrainingEditorDraft d=draft(a,h,auction,mode);
                    require(d.limit[field]==max,"changed capacity");
                    long mask=n==32?0xffffffffL:(1L<<n)-1;
                    require(d.canApply(field,mask)==(n<=max),"apply limit "+field+"/"+n+"/"+max);
                    if(n>max)require(!d.valid()&&d.errors[field]!=null,"over-capacity text allowed");
                    if(n>0)require(d.canToggle(field,0,true,n),"selected card cannot be removed");
                    if(n<32)require(d.canToggle(field,n,false,n)==(n<max),"selector limit");
                    tested++;
                }
            }
        }
        String[] a=blank();a[6]="SA SK";a[7]="HA HK";
        require(!draft(a,"",false,4).valid()&&!draft(a,"",false,-1).valid()&&!draft(a,"",true,4).valid(),"incompatible zones");
        a=blank();a[0]="SA";a[4]="HK";
        TrainingEditorDraft d=draft(a,"HK",false,4);
        require(d.valid()&&d.canToggle(8,9,true,1),"history reference rejected");
        d=draft(a,"SA HK",false,4);
        require(!d.valid()&&!d.canToggle(8,0,false,1)&&d.canToggle(8,0,true,2),"held card in history");
        require(!draft(blank(),"SA",false,4).canToggle(0,0,false,0),"inverse history ownership");
        require(draft(blank(),"SA",false,4).canToggle(4,0,false,0),"history-before-played impossible");
        require(draft(blank(),"SA",false,4).valid(),"incomplete reference rejected");
        a=blank();a[0]="SA";
        d=new TrainingEditorDraft(a,"",false,4,0,0,3,0,1,new String[]{"0","0","0"},new String[]{"S","",""});
        require(!d.valid()&&d.voidErrors[0]!=null&&d.configuration!=null,"void/whist/actor mismatch");
        a=blank();a[0]=cards(0,10);a[1]=cards(10,10);a[2]=cards(20,10);a[7]=cards(30,2);
        require(draft(a,"",true,4).valid()&&draft(a,"",true,4).complete,"valid initial auction");
        require(draft(a,"",false,-1).valid(),"valid initial raspas");
        a[6]=a[7];a[7]="";require(draft(a,"",false,4).valid(),"valid contract");
        a=blank();a[3]="SA SK";
        d=new TrainingEditorDraft(a,"",false,4,0,0,3,0,-1,new String[]{"1","2","3"},new String[]{"","",""});
        require(d.valid()&&d.limit[0]==3&&d.limit[1]==3&&d.limit[2]==4,"relational hand limits");
        System.out.println("PASS editor constraints: "+tested+" phase/field/capacity cases plus phase, history, void, actor, whist and complete-draft checks");
    }
}
