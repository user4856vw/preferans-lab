package org.preferanslab;

import static org.junit.Assert.*;
import static org.preferanslab.StageFourExperimentVerification.*;

import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.EnumMap;
import java.util.EnumSet;
import java.util.List;
import java.util.PriorityQueue;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageFourTriageVerification {
    private static Path root() throws Exception {return Files.createTempDirectory(app().getCacheDir().toPath(),"triage-test-");}
    private static AutomaticExperimentArchive store(Path root) {
        return new AutomaticExperimentArchive(root.toFile(),AutomaticExperimentArchive.MAX_BYTES);
    }

    private static void publish(AutomaticExperimentArchive archive,AutomaticExperimentArchive.Run run,JSONObject output) throws Exception {
        var before=archive.begin(run,run.progress,0,0,"fixture");
        archive.publish(run,before,output,true,0,0,0,0,"fixture");
    }

    @Test public void categoryEvidenceUsesSignedModelRegretSmoothedTailsAndObservedMisere() throws Exception {
        var root=root();
        var archive=store(root);
        var run=archive.create(config(18,3,20,true));
        int failed=0,exemplary=0;
        for(int index=0;index<run.config.count;index++) {
            publish(archive,run,play(run.config,index,ordinary(),20_000));
            var record=archive.deal(run,index);
            List<DealTriage.Finding> rows=DealTriage.classify(record,DealTriage.Settings.defaults());
            if(record.taken>0) {
                assertTrue(rows.stream().anyMatch(f->f.category==DealTriage.Category.MISERE&&f.quantity==record.taken&&f.worlds==0));
                failed++;
            }
            if(rows.stream().anyMatch(f->f.category==DealTriage.Category.EXEMPLARY))exemplary++;
        }
        assertTrue("misère fixture coverage",failed>0);
        assertTrue("favorable observed exemplar",exemplary>0);
        assertEquals(2.0/21,DealTriage.smoothedTail(0,20,20),1e-12);

        // Controlled synthetic estimates on a genuine legal path. All n=20 outcomes
        // put the played card at a possible extreme, with a higher signed mean on another card.
        var original=archive.deal(run,0);
        JSONObject document=new JSONObject(original.document.toString());
        JSONObject outcome=document.getJSONObject("outcome");
        JSONObject step=outcome.getJSONArray("decisions").getJSONObject(0);
        int n=step.getInt("denominator"),played=step.getInt("selected");
        int take=original.taken;
        assertEquals(20,n);
        assertEquals(original.declarer,step.getInt("actor"));
        int hypothetical=take==3?2:3,best=-1;
        JSONArray moves=step.getJSONArray("moves");
        for(int i=0;i<moves.length();i++) {
            JSONArray row=moves.getJSONArray(i);
            int card=row.getInt(0),tricks=card==played?hypothetical:hypothetical-1;
            if(card!=played&&best<0)best=card;
            int[] histogram=new int[11];histogram[tricks]=n;
            row.put(1,tricks*n).put(2,card==played?n:0).put(3,histogram[0]).put(4,new JSONArray(histogram));
        }
        step.put("expected",best).put("voting",played);
        var synthetic=new AutomaticExperimentArchive.Deal(run,document,0,true);
        var settings=new DealTriage.Settings(EnumSet.allOf(DealTriage.Category.class),10,128,0.10,1,0,3);
        List<DealTriage.Finding> rows=DealTriage.classify(synthetic,settings);
        assertTrue(rows.stream().anyMatch(f->f.category==DealTriage.Category.SURPRISE&&f.step==0&&f.worlds==20));
        assertTrue(rows.stream().anyMatch(f->f.category==DealTriage.Category.REGRET&&f.step==0&&f.quantity==1));
        assertTrue(rows.stream().anyMatch(f->f.category==DealTriage.Category.CLOSE&&f.step==0&&f.quantity==0));
        assertTrue(rows.stream().anyMatch(f->f.category==DealTriage.Category.DISAGREEMENT&&f.step==0));
        assertTrue(rows.stream().noneMatch(f->f.category==DealTriage.Category.BIDDING||f.category==DealTriage.Category.UNSTABLE));
        var strict=new DealTriage.Settings(EnumSet.allOf(DealTriage.Category.class),10,128,0.09,1.01,0,3);
        var rejected=DealTriage.classify(synthetic,strict);
        assertTrue(rejected.stream().noneMatch(f->f.step==0&&(f.category==DealTriage.Category.REGRET||f.category==DealTriage.Category.SURPRISE)));
        // A cheap one-seat suit maximum classifies an actual stored setup, with no numerical estimate attached.
        boolean distribution=false;
        for(int i=0;i<run.progress.next;i++)distribution|=DealTriage.classify(archive.deal(run,i),settings).stream()
                .anyMatch(f->f.category==DealTriage.Category.DISTRIBUTION&&f.step<0&&f.worlds==0&&f.quantity>=3);
        assertTrue("unusual distribution fixture coverage",distribution);
    }

    @Test public void disagreementUsesSharedEstimatesAcrossPoliciesAndRetainsDeterministicTies() throws Exception {
        JSONArray results=new JSONArray();
        for(String policy:new String[]{PairedExperiment.VOTE,PairedExperiment.MEAN}) {
            List<DealTriage.Finding> findings=new ArrayList<>();
            for(int expectedSum:new int[]{16,24,12}) {
                var view=disagreementFixture(policy,expectedSum,0);
                var other=disagreementFixture(PairedExperiment.VOTE.equals(policy)?PairedExperiment.MEAN:PairedExperiment.VOTE,
                        expectedSum,0);
                assertEquals(withoutPolicy(view.raw),withoutPolicy(other.raw));
                assertNotEquals(view.selected,other.selected);
                assertEquals(PairedExperiment.VOTE.equals(policy)?1:0,view.selected);
                assertEquals(20,view.denominator); // Configured maximum is 32.
                assertEquals(expectedSum,view.move(view.expected).sum);
                assertEquals(12,view.move(view.voting).sum);
                assertEquals(12,view.move(view.voting).votes);
                double gap=(expectedSum-12)/20.0;
                var row=DealTriage.disagreement(expectedSum==24?7:1,0,view,1);
                assertNotNull(row); // A change of recommendation with equal means still counts.
                assertEquals(gap,row.quantity,1e-12);
                assertEquals(gap,row.priority,1e-12);
                assertEquals(gap,DealTriage.disagreement(row.deal,0,other,1).quantity,1e-12);
                assertEquals(PairedExperiment.MEAN.equals(policy)?0:gap,DealTriage.signedMeanGap(view,view.selected,1),1e-12);
                assertEquals(20,row.worlds);
                assertTrue(row.reason.contains("Голосование · K♠"));
                assertTrue(row.reason.contains("Ожидаемые взятки · A♠"));
                assertTrue(row.reason.contains("n=20"));
                assertFalse(row.document().isNull("step"));
                assertTrue(row.document().isNull("subjectSeat"));
                findings.add(row);
                results.put(row.document().put("activePolicy",policy).put("selected",view.selected));
            }
            // The late-input tie has the same gap and a lower immutable ordinal.
            var mirror=disagreementFixture(policy,24,1);
            assertEquals(36,mirror.move(mirror.expected).sum);
            assertEquals(48,mirror.move(mirror.voting).sum);
            assertEquals(1,mirror.voting);
            assertEquals(0,mirror.expected);
            var tie=DealTriage.disagreement(3,0,mirror,-1);
            assertEquals(0.60,tie.quantity,1e-12);
            assertEquals(PairedExperiment.MEAN.equals(policy)?0:0.60,DealTriage.signedMeanGap(mirror,mirror.selected,-1),1e-12);
            findings.add(tie);
            results.put(tie.document().put("activePolicy",policy).put("minimizing",true));
            EnumMap<DealTriage.Category,PriorityQueue<DealTriage.Finding>> queues=new EnumMap<>(DealTriage.Category.class);
            for(DealTriage.Category c:DealTriage.Category.values())
                queues.put(c,new PriorityQueue<>(java.util.Comparator.comparingInt(f->-f.deal)));
            queues.get(DealTriage.Category.DISAGREEMENT).addAll(findings);
            var sorted=new DealTriage.Catalogue(queues,new EnumMap<>(DealTriage.Category.class),4)
                    .rows.get(DealTriage.Category.DISAGREEMENT);
            assertSame(tie,sorted.get(0));
            assertSame(findings.get(1),sorted.get(1));
            assertSame(findings.get(0),sorted.get(2));
            assertSame(findings.get(2),sorted.get(3));
        }
        artifact("siv-r01-disagreement.json",results.toString()+"\n");
    }

    private static String withoutPolicy(JSONObject input) throws Exception {
        JSONObject copy=new JSONObject(input.toString());
        copy.remove("policy");
        copy.remove("selected");
        return copy.toString();
    }

    private static AutomaticExperimentArchive.Observation disagreementFixture(String policy,int expectedSum,int declarer)
            throws Exception {
        // With the ordinary declarer maximizing, card 1 wins twelve worlds 1:0.
        // Card 0 wins the remaining eight worlds with 1–3 tricks. A defender
        // mirror complements each count against 3 without changing the winners.
        int[] expected=expectedSum==12?new int[]{12,4,4,0}:expectedSum==16?new int[]{12,0,8,0}:new int[]{12,0,0,8};
        int[][] samples={expected,{8,12,0,0},{20,0,0,0}};
        int[] votes={8,12,0};
        JSONArray moves=new JSONArray();
        for(int card=0;card<samples.length;card++) {
            int[] histogram=new int[11];
            int sum=0;
            for(int tricks=0;tricks<4;tricks++) {
                int outcome=declarer==0?tricks:3-tricks;
                histogram[outcome]=samples[card][tricks];
                sum+=outcome*samples[card][tricks];
            }
            moves.put(new JSONArray().put(card).put(sum).put(votes[card]).put(histogram[0]).put(new JSONArray(histogram)));
        }
        var config=new AutomaticExperiment.Config(8,3,32,4,false,16417,496913,policy);
        JSONObject raw=new JSONObject().put("actor",0).put("leader",0).put("taken",0)
                .put("selected",PairedExperiment.VOTE.equals(policy)?1:0).put("voting",1).put("expected",0)
                .put("own",7).put("unseen",504).put("legal",7).put("support",20).put("denominator",20)
                .put("analysisSeed","496913").put("method","exhaustive").put("policy",policy)
                .put("excluded",new JSONArray(new long[3])).put("table",new JSONArray())
                .put("remaining",new JSONArray(new int[]{3,3,3})).put("moves",moves);
        return new AutomaticExperimentArchive.Observation(raw,config,config.budget,declarer);
    }

    @Test public void errorsBypassFiltersAndLimitsAndHaveStableOrder() throws Exception {
        var archive=store(root());
        var run=archive.create(config(12,1,1,false));
        for(int i=0;i<12;i++){
            var stop=ordinary();stop.pause();
            JSONObject error=play(run.config,i,stop,20_000).put("status","engine-error").put("diagnostic","fixture invariant");
            publish(archive,run,error);
        }
        var filter=new DealTriage.Settings(EnumSet.of(DealTriage.Category.CLOSE),10,128,0.1,0.25,0.05,6);
        DealTriage.Catalogue catalogue=DealTriage.scan(archive,run,filter,null);
        assertEquals(12,catalogue.count(DealTriage.Category.ERROR));
        assertEquals(12,catalogue.rows.get(DealTriage.Category.ERROR).size());
        for(int i=0;i<12;i++) assertEquals(i,catalogue.rows.get(DealTriage.Category.ERROR).get(i).deal);
        assertEquals(0,run.progress.complete);
        assertEquals(12,run.progress.failed);
    }

    @Test public void deeperAnalysisIsBoundedCancellableAndBoundToTheRecordedObservation() throws Exception {
        Path dir=root();
        var archive=store(dir);
        var run=archive.create(config(16,4,1,false));
        List<byte[]> pinned=new ArrayList<>();
        for(int i=0;i<16;i++){
            publish(archive,run,play(run.config,i,ordinary(),20_000));
            pinned.add(Files.readAllBytes(dir.resolve(run.id).resolve("deal-"+i+".json")));
        }
        var settings=new DealTriage.Settings(EnumSet.of(DealTriage.Category.CLOSE),100,128,0.1,0.25,10,6);
        var catalogue=DealTriage.scan(archive,run,settings,null);
        assertEquals(16,catalogue.scanned);
        assertEquals(16,catalogue.rows.get(DealTriage.Category.CLOSE).size());
        JSONObject deep=DealTriage.deepen(archive,run,settings,catalogue,ordinary());
        JSONArray rows=deep.getJSONArray("rows");
        assertTrue(rows.length()>0);
        assertTrue(deep.getInt("allocationsReserved")<=DealTriage.DEEP_TOTAL_BUDGET);
        assertTrue(deep.getInt("attempted")<=DealTriage.DEEP_MAX_POSITIONS);
        assertTrue("deduplication fixture",deep.getInt("duplicatePatterns")>0);
        int allocations=0,swaps=0;
        for(int i=0;i<rows.length();i++){
            JSONObject row=rows.getJSONObject(i);
            assertEquals(row.toString(),"evaluated",row.getString("status"));
            var record=archive.deal(run,row.getInt("deal"));
            int step=row.getInt("step");
            var observation=record.observation(step);
            assertEquals(observation.actor,row.getInt("actor"));
            assertEquals(observation.denominator,row.getInt("originalWorlds"));
            assertEquals(Math.min(observation.support,128),row.getInt("actualWorlds"));
            assertEquals(observation.selected!=row.getInt("selected"),row.getBoolean("unstable"));
            if(row.getBoolean("unstable"))swaps++;
            assertArrayEquals(record.path,record.training(step,false).recorded());
            allocations+=row.getInt("actualWorlds");
        }
        artifact("wp9-deep-positive.json",deep.toString()+"\n");
        assertTrue("unstable decision fixture",swaps>0);
        assertEquals(allocations,deep.getInt("completedAllocations"));
        assertEquals(deep.toString(),archive.comparison(run).toString());
        var stop=ordinary();stop.stop();
        JSONObject stopped=DealTriage.deepen(archive,run,settings,catalogue,stop);
        assertEquals("stopped",stopped.getString("status"));
        assertEquals(0,stopped.getInt("attempted"));
        assertEquals(2,archive.comparisons(run).size());
        assertTrue(archive.comparisons(run).stream().anyMatch(name->{
            try{return archive.comparison(run,name).toString().equals(deep.toString());}
            catch(Exception failure){throw new AssertionError(failure);}
        }));
        artifact("wp9-deep-cancelled.json",stopped.toString()+"\n");
        for(int i=0;i<pinned.size();i++)assertArrayEquals(pinned.get(i),Files.readAllBytes(dir.resolve(run.id).resolve("deal-"+i+".json")));
    }

    @Test public void secondPassCannotReadSubstitutedConcealedHands() throws Exception {
        // Same actor-local 3-card position supplied twice. No actual opponent mask is in the deep JNI interface.
        var archive=store(root());
        var run=archive.create(config(1,3,3,false));
        publish(archive,run,play(run.config,0,ordinary(),20_000));
        var deal=archive.deal(run,0);
        var info=deal.observation(0);
        String first=analyze(deal,info);
        long temporary=deal.hands[1];
        deal.hands[1]=deal.hands[2];deal.hands[2]=temporary;
        assertNotEquals(temporary,deal.hands[1]);
        assertEquals(first,analyze(deal,info));
        JSONObject raw=new JSONObject(first);
        assertEquals(info.own,raw.getLong("own"));
        assertEquals(info.unseen,raw.getLong("unseen"));
        assertEquals(20,raw.getInt("denominator"));
    }

    private static String analyze(AutomaticExperimentArchive.Deal d,AutomaticExperimentArchive.Observation s) {
        return AutomaticExperiment.evaluateObservation(s.actor,s.leader,d.declarer,d.run.config.trump,d.run.config.misere,
                s.own,s.unseen,s.remaining,s.excluded,s.table,s.taken,128,s.seed,s.policy,ordinary(),20_000);
    }
}
