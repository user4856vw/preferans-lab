package org.preferanslab;
import android.view.View;
import android.text.Layout;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class TrainingInstructionsVerification extends LocalTableVerification {
    @Test public void sixRoutesAndReadableInstructionText() throws Exception {
        for(boolean openCards:new boolean[]{false,true}){
            for(int route=0;route<3;route++){
                reset();TableActivity t=open(false,openCards);
                t.paused=true;t.leader=0;
                if(route==0){t.mode=4;t.load();}
                else t.startPracticeAuction(route==2);
                String help=t.trainingInstructions();
                assertTrue(help,help.contains(openCards?"Открытые карты":"Закрытые карты"));
                assertTrue(help,help.contains(new String[]{"Начало: заданный контракт","Начало: с торговлей","Начало: распасовка"}[route]));
                assertEquals(help,t.trainingHelp.getText().toString());
                if(route==2)assertTrue(help,help.contains("эвристику распасовки"));
                for(float scale:new float[]{1f,1.5f,2f}){
                    t.trainingHelp.setTextSize(13*scale);
                    for(int width:new int[]{164,320}){
                        t.trainingHelp.measure(View.MeasureSpec.makeMeasureSpec(t.dp(width),View.MeasureSpec.EXACTLY),View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED));
                        t.trainingHelp.layout(0,0,t.trainingHelp.getMeasuredWidth(),t.trainingHelp.getMeasuredHeight());
                        Layout layout=t.trainingHelp.getLayout();
                        assertNotNull(layout);
                        assertEquals(help.length(),layout.getLineEnd(layout.getLineCount()-1));
                        for(int line=0;line<layout.getLineCount();line++)assertEquals(0,layout.getEllipsisCount(line));
                        assertTrue(t.trainingHelp.getHeight()>=layout.getHeight()+t.trainingHelp.getCompoundPaddingTop()+t.trainingHelp.getCompoundPaddingBottom());
                    }
                }
                close();
            }
        }
    }
}
