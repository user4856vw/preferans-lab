package org.preferanslab;

/** Non-destructive draft constraints. Complete drafts still go through native replay. */
final class TrainingEditorDraft {
    static final int HAND0=0,HAND1=1,HAND2=2,TABLE=3,PLAYED=4,OUT=5,DISCARD=6,TALON=7,HISTORY=8;
    static final String PHASE="Поле не используется в выбранном режиме. Очистите его или измените режим.";
    static final String CAPACITY="Слишком много карт в поле. Максимум: ";
    static final String HISTORY_CONFLICT="История ссылается на карту вне завершённых взяток.";
    static final String VOID_CONFLICT="У игрока есть карта указанной отсутствующей масти.";
    static final String TRICKS="Укажите число взяток от 0 до 10.";
    static final String TRICK_TOTAL="Всего взяток не может быть больше 10.";
    static final String ACTOR="Чей ход не соответствует выходу и картам на столе.";
    static final String LEADER="В первой взятке выход должен принадлежать первой руке.";
    static final String WHIST="Обязательства защиты не соответствуют контракту или разыгрывающему.";
    static final String SUITS="Введите масти как S H D C.";
    static final String PARTITION="Карты, история и число взяток не образуют допустимую позицию.";
    final TrainingCardEditor.Inspection ownership;
    final String[] errors=new String[9],trickErrors=new String[3],voidErrors=new String[3];
    final int[] limit=new int[9];
    final long[] blocked=new long[9];
    final boolean complete;
    final String configuration;
    final long history;

    TrainingEditorDraft(String[] physical,String prefix,boolean auction,int mode,int first,int leader,
                        int actorChoice,int declarer,int whistMask,String[] tricks,String[] voids){
        if(physical.length!=8||tricks.length!=3||voids.length!=3)throw new IllegalArgumentException("Invalid draft structure");
        ownership=new TrainingCardEditor.Inspection(physical);
        long union=0;for(long mask:ownership.masks)union|=mask;
        complete=union==0xffffffffL;
        TrainingCardEditor.Inspection reference=new TrainingCardEditor.Inspection(new String[]{prefix});
        history=reference.masks[0];
        int total=0;boolean validTricks=true;
        for(int p=0;p<3;p++){
            String value=tricks[p].trim();
            // An empty unfinished numeric input is not a valid launch value,
            // but remains editable.
            try{
                int n=Integer.parseInt(value);
                if(n<0||n>10)throw new NumberFormatException();
                total+=n;
                if(auction&&n!=0)trickErrors[p]=PHASE;
            }catch(NumberFormatException e){trickErrors[p]=TRICKS;validTricks=false;}
            try{
                long absent=suitMask(voids[p]);
                if(auction&&absent!=0)voidErrors[p]=PHASE;
                else if((absent&ownership.masks[p])!=0)voidErrors[p]=VOID_CONFLICT;
            }catch(IllegalArgumentException e){voidErrors[p]=SUITS;}
        }
        String config=null;
        if(validTricks&&total>10)config=TRICK_TOTAL;
        int onTable=Long.bitCount(ownership.masks[TABLE]);
        if(auction){
            if(actorChoice>0||whistMask!=-1)config=PHASE;
        }else{
            if(actorChoice>0&&actorChoice-1!=(leader+onTable)%3)config=ACTOR;
            // Do not infer the final number of completed tricks from an
            // incomplete draft. First-trick leader and count equality are
            // checked when the physical partition is complete.
            if(complete&&validTricks&&total==0&&leader!=first)config=LEADER;
            if(whistMask!=-1&&((mode>=0&&mode<5)?
                    whistMask<=0||(whistMask&(1<<declarer))!=0:whistMask!=0))config=WHIST;
        }
        for(int i=0;i<3;i++){
            int playedThisTrick=0;
            for(int j=0;j<Math.min(2,onTable);j++)if((leader+j)%3==i)playedThisTrick=1;
            limit[i]=auction?10:Math.max(0,10-(validTricks?Math.min(total,10):0)-playedThisTrick);
        }
        limit[TABLE]=auction?0:2;
        limit[PLAYED]=auction?0:30;
        // A short training position may explicitly exclude many cards; the
        // full-deck authority decides whether the out zone is appropriate.
        limit[OUT]=auction||mode==-1?0:29;
        limit[DISCARD]=auction||mode==-1?0:2;
        limit[TALON]=auction||mode==-1?2:0;
        limit[HISTORY]=auction?0:30;
        for(int i=0;i<8;i++){
            blocked[i]=ownership.elsewhere(i);
            // History can be entered first. Its cards are reserved for the
            // completed-play inventory, not any other physical location.
            if(i!=PLAYED)blocked[i]|=history;
        }
        blocked[HISTORY]=union&~ownership.masks[PLAYED];
        // Include conflicting non-played owners even if already also typed
        // into the played field.
        for(int i=0;i<8;i++)if(i!=PLAYED)blocked[HISTORY]|=ownership.masks[i];
        for(int i=0;i<9;i++){
            long mask=i==HISTORY?history:ownership.masks[i];
            if(limit[i]==0&&mask!=0)errors[i]=PHASE;
            else if(Long.bitCount(mask)>limit[i])errors[i]=CAPACITY;
            else if((i==HISTORY&&((history&blocked[HISTORY])!=0))||
                    (i!=HISTORY&&i!=PLAYED&&(mask&history)!=0))errors[i]=HISTORY_CONFLICT;
        }
        if(reference.malformed[0])errors[HISTORY]="Неверная запись карт или повтор в одном поле.";
        // Where all 32 locations are known, chronology cannot be completed
        // later by adding missing cards. Nonempty history must match played.
        if(complete&&history!=0&&history!=ownership.masks[PLAYED])errors[HISTORY]=PARTITION;
        configuration=config;
    }

    boolean valid(){
        if(!ownership.valid()||configuration!=null)return false;
        for(String[] messages:new String[][]{errors,trickErrors,voidErrors})for(String error:messages)if(error!=null)return false;
        return true;
    }

    boolean canToggle(int field,int card,boolean selected,int count){
        return selected||(count<limit[field]&&(blocked[field]&(1L<<card))==0);
    }

    boolean canApply(int field,long chosen){
        return Long.bitCount(chosen)<=limit[field]&&(chosen&blocked[field])==0;
    }

    static long suitMask(String text){
        long result=0;
        for(char suit:text.toUpperCase(java.util.Locale.ROOT).replaceAll("\\s+","").toCharArray()){
            int number="SHDC".indexOf(suit);
            if(number<0)throw new IllegalArgumentException(SUITS);
            result|=255L<<(8*number);
        }
        return result;
    }
}
