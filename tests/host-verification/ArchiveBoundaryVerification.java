package org.preferanslab;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;
@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class ArchiveBoundaryVerification extends LocalTableVerification {
    @Test public void activeDealCannotBeArchivedEvenWithRecordedFlag() throws Exception {
        reset();TableActivity t=open(true,false);pickup(t);
        prefs(TableActivity.COMPLETED_ARCHIVE).edit().clear().commit();
        assertFalse(t.done());
        for(boolean recorded:new boolean[]{false,true}){
            t.finishedRecorded=recorded;
            try{t.completedArchiveEntry();fail("active deal accepted");}
            catch(IllegalStateException expected){}
            t.saveCompletedDeal();
            assertTrue(prefs(TableActivity.COMPLETED_ARCHIVE).getAll().isEmpty());
        }
        t.finishedRecorded=false;
    }
    @Test public void pausedRecoveryDoesNotRestartAuto() throws Exception {
        reset();TableActivity t=open(true,false);pickup(t);
        t.paused=true;t.saveSession();close();
        t=open(true,false);
        assertTrue(t.sessionReady);assertTrue(t.paused);assertFalse(t.auto);
        assertEquals(1,t.phase());
    }

    @Test public void completedArchiveAndSharedReplayAreIsolatedAcrossRestart() throws Exception {
        reset();TableActivity t=open(true,false);
        prefs(TableActivity.COMPLETED_ARCHIVE).edit().clear().commit();
        t.paused=true;t.leader=0;t.auction.clear();
        t.auction.addAll(java.util.Arrays.asList(-1,-1,-1));t.load();
        while(!t.done())t.append(t.read(2).getInt("recommendation"));
        assertTrue(t.finishedRecorded);assertEquals(30,t.path.size());
        String pool=prefs(TableActivity.SESSION).getString("state",null);
        java.util.Map<String,?> stats=prefs("competitive_rounds_v1").getAll();
        assertFalse(stats.isEmpty());
        t.saveCompletedDeal();
        t.saveCompletedDeal();
        DealArchive archive=new DealArchive(t);
        assertEquals(1,archive.list().size());
        DealArchive.Entry entry=archive.list().get(0);
        JSONObject share=DealExport.fixture(t);
        String imported=archive.importCompleted(share);
        archive.rename(entry.id,"Архивная раздача");
        close();
        t=open(true,false);
        assertEquals(2,t.dealer());
        assertEquals("3-я рука",t.handPositionLabel(t.dealer()));
        assertTrue(t.boardPlayer(2).endsWith("Сдаёт"));
        archive=new DealArchive(t);
        assertEquals("Архивная раздача",archive.read(entry.id).title);
        assertEquals(2,archive.list().size());
        for(String id:new String[]{entry.id,imported}){
            DealArchive.Replay replay=DealArchive.Replay.fromEntry(archive.read(id));
            assertEquals(30,replay.recorded.length);
            assertEquals(0,replay.terminal.getLong("legal"));
            assertEquals(t.model.getJSONArray("tricks").toString(), replay.terminal.getJSONArray("tricks").toString());
            JSONObject initial=replay.at(new int[0]);
            int card=Long.numberOfTrailingZeros(initial.getLong("legal"));
            assertTrue(card<32);
            assertNotEquals(initial.getString("hands"), replay.at(new int[]{card}).getString("hands"));
            assertEquals(initial.toString(),replay.at(new int[0]).toString());
            try{replay.at(new int[]{card,card});fail("duplicate card accepted in training");}
            catch(IllegalArgumentException expected){}
        }
        JSONObject partial=new JSONObject(share.toString());
        partial.getJSONArray("play").remove(29);
        try{archive.importCompleted(partial);fail("unfinished share accepted");}
        catch(org.json.JSONException expected){}
        archive.delete(entry.id);
        assertEquals(1,new DealArchive(t).list().size());
        assertEquals(pool,prefs(TableActivity.SESSION).getString("state",null));
        assertEquals(stats,prefs("competitive_rounds_v1").getAll());
        t.fresh(true);
        assertEquals(0,t.dealer());
        assertTrue(t.boardPlayer(0).endsWith("Сдаёт"));
        assertFalse(t.boardPlayer(2).endsWith("Сдаёт"));
    }

    @Test public void approvedTerminationClearsOnlyTheCurrentSession() {
        reset();TableActivity t=open(true,false);pickup(t);
        t.endPool();
        assertTrue(t.isFinishing());
        assertFalse(prefs(TableActivity.SESSION).contains("state"));
        close();
        t=open(true,false);
        assertTrue(t.sessionReady);assertTrue(t.auction.isEmpty());assertEquals(1,t.dealNumber);
    }

    @Test public void competitiveAdviceLeavesTheTrainingCountersUnchanged() throws Exception {
        reset();TableActivity t=open(true,false);pickup(t);
        java.util.Map<String,?> training=prefs("cardplay_stats_v1").getAll();
        t.applyPanelPreference(true);
        waitUntil(t,t.pickup::ready);
        assertTrue(t.usedHint);
        assertEquals(training,prefs("cardplay_stats_v1").getAll());

        t.applyPanelPreference(false);
        t.auction.clear();t.auction.addAll(java.util.Arrays.asList(-1,-1,-1));
        t.selected=0;t.load();
        for(int i=0;i<8&&Long.bitCount(t.model.optLong("legal"))<2;i++){t.seed++;t.load();}
        assertEquals(0,t.next());assertTrue(Long.bitCount(t.model.optLong("legal"))>=2);
        t.compute(1);
        waitUntil(t,t::currentAdvice);
        assertTrue(logged(t,"card-estimates").has("recommendation"));
        assertEquals(training,prefs("cardplay_stats_v1").getAll());
    }
}
