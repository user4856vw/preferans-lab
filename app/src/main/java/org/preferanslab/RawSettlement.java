package org.preferanslab;

/** Raw per-deal awards are not cumulative balances. Native scoring remains authoritative. */
final class RawSettlement {
    private RawSettlement() {}
    static final int LENINGRAD=2, MAX_CREDIT=6;

    // Five vectors: pool, mountain, and the three directed whist rows.
    static void validate(int[][] delta,int profile,int bid,int declarer,boolean unplayed,
                         int[] tricks,int[] priorMountain) {
        require(delta.length==5,"Invalid settlement shape");
        boolean credit=false;
        for(int i=0;i<5;i++){
            require(delta[i].length==3,"Invalid settlement vector");
            for(int v:delta[i]) {
                require(v>=0||(i==1&&profile==LENINGRAD&&v>=-MAX_CREDIT),"Invalid raw settlement delta");
                if(v<0)credit=true;
            }
        }
        if(!credit&&!(profile==LENINGRAD&&tricks!=null&&bid==-1&&declarer==-1&&!unplayed))return;
        // An older row without classification has only the profile and raw
        // awards. Preserve that evidence, without inventing its trick record.
        if(tricks==null){
            for(int seat=0;seat<3;seat++)if(delta[1][seat]<0){
                long price=(long)delta[0][seat]-delta[1][seat];
                require(price==2||price==4||price==6,"Invalid legacy mountain credit");
                if(priorMountain!=null)
                    require(-delta[1][seat]==Math.min((int)price,priorMountain[seat]),"Invalid legacy credit basis");
            }
            return;
        }
        require(bid==-1&&declarer==-1&&!unplayed&&tricks.length==3,"Mountain credit is only valid on played Leningrad passout");
        // Infer the actual price from a trick-taking seat. It is not
        // supplied by the UI and is not used to compute production awards.
        int price=0, total=0;
        for(int seat=0;seat<3;seat++){
            int t=tricks[seat];require(t>=0&&t<=10,"Invalid trick count");total+=t;
            if(t>0){
                int award=delta[1][seat];
                require(award%t==0,"Invalid passout price");
                int candidate=award/t;
                require((candidate==2||candidate==4||candidate==6)&&(price==0||price==candidate),"Inconsistent passout price");
                price=candidate;
            }
        }
        require(total==10&&price>0,"Invalid played passout trick count");
        for(int seat=0;seat<3;seat++){
            if(tricks[seat]>0)require(delta[0][seat]==0,"Invalid trick-taking pool award");
            else {
                int reduction=-delta[1][seat];
                require(reduction>=0&&reduction<=price&&(long)delta[0][seat]+reduction==price,"Invalid zero-trick credit");
                if(priorMountain!=null)
                    require(reduction==Math.min(price,priorMountain[seat]),"Incorrect prior mountain credit");
            }
            for(int other=0;other<3;other++)require(delta[2+seat][other]==0,"Invalid Leningrad passout whists");
        }
    }

    /** Apply atomically to a new balance; never partially mutate the input. */
    static int[][] added(int[][] balance,int[][] delta){
        int[][] next=new int[5][3];
        for(int i=0;i<5;i++)for(int seat=0;seat<3;seat++){
            long total=(long)balance[i][seat]+delta[i][seat];
            require(total>=0&&total<=Integer.MAX_VALUE,"Invalid cumulative score");
            next[i][seat]=(int)total;
        }
        return next;
    }

    static String signed(int value){return value>=0?"+"+value:Integer.toString(value);}
    private static void require(boolean valid,String message){
        if(!valid)throw new IllegalArgumentException(message);
    }
}
