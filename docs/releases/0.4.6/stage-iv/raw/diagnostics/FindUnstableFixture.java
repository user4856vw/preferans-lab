package org.preferanslab;
import org.json.*;
import org.junit.*;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.*;
@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class FindUnstableFixture {
    @Test public void search() throws Exception {
        for(boolean misere:new boolean[]{false,true}) for(String policy:new String[]{PairedExperiment.VOTE,PairedExperiment.MEAN}){
            int matches=0;
            var config=new AutomaticExperiment.Config(16,4,1,4,misere,16417,496913,policy);
            for(int index=0;index<16;index++){
                var deal=StageFourExperimentVerification.play(config,index,StageFourExperimentVerification.ordinary(),20000);
                var steps=deal.getJSONArray("decisions");
                for(int i=0;i<steps.length();i++){
                    var row=steps.getJSONObject(i);
                    var info=new AutomaticExperimentArchive.Observation(row,config,1,deal.getInt("declarer"));
                    if(info.denominator==0||info.support<2)continue;
                    var raw=AutomaticExperiment.evaluateObservation(info.actor,info.leader,deal.getInt("declarer"),config.trump,
                        config.misere,info.own,info.unseen,info.remaining,info.excluded,info.table,info.taken,128,info.seed,info.policy,
                        StageFourExperimentVerification.ordinary(),20000);
                    var deeper=new JSONObject(raw);
                    if(info.selected!=deeper.getInt("selected")){
                        matches++;
                        if(matches<=2) System.out.printf("UNSTABLE misere=%s policy=%s deal=%d step=%d original=%d deep=%d sample=%d/%d%n",
                            misere,policy,index,i,info.selected,deeper.getInt("selected"),info.denominator,deeper.getInt("denominator"));
                    }
                }
            }
            System.out.printf("TOTAL misere=%s policy=%s changed=%d%n",misere,policy,matches);
        }
    }
}
