package org.preferanslab;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class SelectedClassVerification extends LocalTableVerification {
    @Test public void selectedClassCommitsActualManualMove() throws Exception {
        reset();
        TableActivity t=open(false,false);
        int king=-1,queen=-1,seven=-1;
        for(int c=0;c<32;c++){
            String name=t.cardName(c);
            if(name.equals("К♠")||name.equals("K♠"))king=c;
            if(name.equals("Д♠")||name.equals("Q♠"))queen=c;
            if(name.equals("7♠"))seven=c;
        }
        assertTrue("actual card encoding: "+king+","+queen+","+seven,king>=0&&queen>=0&&seven>=0);
        long high=(1L<<king)|(1L<<queen), low=1L<<seven;
        long seedFound=-1,discardFound=0;
        t.leader=0;t.mode=4;t.paused=true;t.hold=false;
        for(long seed=2026120900L;seed<2026122900L;seed++){
            t.seed=seed;t.discard=0;t.path.clear();t.load();
            long own=t.model.optLong("own");
            if((own&(high|low))!=(high|low))continue;
            long spare=own&~(high|low);
            long first=Long.lowestOneBit(spare);
            t.discard=first|Long.lowestOneBit(spare&~first);
            t.load();
            long legal=t.model.optLong("legal");
            if(EquivalentCards.selectedClass(king,legal,t.model.optLong("own"),t.discard,0)==high &&
               EquivalentCards.selectedClass(seven,legal,t.model.optLong("own"),t.discard,0)==low){
                seedFound=seed;discardFound=t.discard;break;
            }
        }
        assertTrue("reachable K/Q/7 class fixture",seedFound>=0);
        for(boolean enabled:new boolean[]{false,true}){
            for(int tap:new int[]{king,queen,seven}){
                for(long analysis=0;analysis<12;analysis++){
                    t.paused=true;t.seed=seedFound;t.analysis=analysis;t.discard=discardFound;
                    t.path.clear();t.hold=false;t.autoEquivalent=enabled;t.load();
                    assertTrue(t.humanDecision());
                    assertEquals(-1,t.equivalentManualCard());
                    t.tap(tap);
                    assertEquals("manual move committed",1,t.path.size());
                    int actual=t.path.get(0);
                    if(!enabled||tap==seven)assertEquals(tap,actual);
                    else assertTrue(actual==king||actual==queen);
                }
            }
        }
    }
}
