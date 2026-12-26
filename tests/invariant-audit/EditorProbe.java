package org.preferanslab;

/** Diagnostic of actual ownership inspection; final editor-domain validation
 * is performed separately by TrainingScenario/TrainingAuction. */
public final class EditorProbe {
    private static void observe(String label,String[] fields) {
        boolean valid=new TrainingCardEditor.Inspection(fields).valid();
        TrainingEditorDraft draft=new TrainingEditorDraft(fields,"",false,4,0,0,0,0,-1,
            new String[]{"0","0","0"},new String[]{"","",""});
        if(draft.valid())throw new AssertionError("invalid editor draft accepted: "+label);
        System.out.println(label+" ownershipInspectionValid="+valid+" domainDraftValid="+draft.valid());
    }
    public static void main(String[] args) {
        // Field order: 3 hands, table, completed cards, public-out, discard, talon.
        // Individually distinct cards are not necessarily valid in a given role.
        observe("INV-02 duplicate across hands",new String[]{"SA","SA","","","","","",""});
        observe("INV-03 eleven in one hand",new String[]{"SA SK SQ SJ ST S9 S8 S7 HA HK HQ","","","","","","",""});
        observe("INV-03 three on table",new String[]{"","","","SA SK SQ","","","",""});
        observe("INV-03 three in discard",new String[]{"","","","","","","SA SK SQ",""});
        observe("INV-03 three in talon",new String[]{"","","","","","","","SA SK SQ"});
        observe("INV-04 simultaneous talon and discard",new String[]{"","","","","","","SA SK","HA HK"});
    }
}
