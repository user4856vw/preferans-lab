package org.preferanslab;
import org.junit.Test;
import static org.junit.Assert.*;
public class AnalysisBudgetTest {
    @Test public void existingBudgetsAndDefaultAreUnchanged(){
        assertEquals(32,AnalysisBudget.count(AnalysisBudget.DEFAULT_INDEX));
        for(int i=0;i<3;i++){int n=new int[]{8,32,128}[i];assertEquals(n,AnalysisBudget.count(i));assertEquals(i,AnalysisBudget.index(n));}
        assertEquals(AnalysisBudget.DEFAULT_INDEX,AnalysisBudget.index(-1));
    }
    @Test public void labelsExplainAllChoices(){
        for(boolean russian:new boolean[]{true,false}){
            String[] labels=AnalysisBudget.labels(russian);assertEquals(3,labels.length);
            for(int i=0;i<3;i++){
                assertFalse(labels[i].matches("[0-9]+"));
                assertTrue(AnalysisBudget.explanation(i,russian,false).contains(Integer.toString(AnalysisBudget.count(i))));
                assertTrue(AnalysisBudget.explanation(i,russian,false).contains(russian?"не гарантирует":"do not guarantee"));
            }
            assertTrue(AnalysisBudget.explanation(1,russian,true).contains(russian?"не применяется":"does not apply"));
        }
    }
}
