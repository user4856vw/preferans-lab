package org.preferanslab;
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
}
