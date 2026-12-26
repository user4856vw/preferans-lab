package org.preferanslab;

/** Card partition for editable fields. Ordered history is a reference, not a second owner. */
final class TrainingCardEditor {
    private TrainingCardEditor() {}

    static int[] cards(String text) {
        if (text.trim().isEmpty()) return new int[0];
        String[] parts = text.trim().split("\\s+");
        if (parts.length > 32) throw new IllegalArgumentException("Слишком много карт");
        int[] result = new int[parts.length];
        long mask = 0;
        for (int i = 0; i < parts.length; i++) {
            String name = parts[i].toUpperCase(java.util.Locale.ROOT);
            if (name.length() != 2) throw new IllegalArgumentException("Карта " + name);
            int suit = "SHDC".indexOf(name.charAt(0));
            int rank = "AKQJT987".indexOf(name.charAt(1));
            if (suit < 0 || rank < 0) throw new IllegalArgumentException("Карта " + name);
            result[i] = suit * 8 + rank;
            long bit = 1L << result[i];
            if ((mask & bit) != 0) throw new IllegalArgumentException("Карта повторена " + name);
            mask |= bit;
        }
        return result;
    }


    static long mask(int[] cards) {
        long mask=0;
        for(int card:cards)mask|=1L<<card;
        return mask;
    }

    static String glyph(int card) {
        return "AKQJT987".charAt(card%8)+String.valueOf("♠♥♦♣".charAt(card/8));
    }

    static final class Inspection {
        final long[] masks;
        final boolean[] malformed;
        Inspection(String[] fields) {
            masks=new long[fields.length];malformed=new boolean[fields.length];
            for(int i=0;i<fields.length;i++){
                try{masks[i]=mask(cards(fields[i]));}
                catch(IllegalArgumentException invalid){
                    malformed[i]=true;
                    // During text entry a field can temporarily be incomplete or
                    // contain duplicates. Still reserve every recognizable card.
                    for(String token:fields[i].trim().split("\\s+")){
                        try{masks[i]|=mask(cards(token));}
                        catch(IllegalArgumentException ignored){}
                    }
                }
            }
        }
        long elsewhere(int field) {
            long result=0;
            for(int i=0;i<masks.length;i++)if(i!=field)result|=masks[i];
            return result;
        }
        long conflicts(int field){return masks[field]&elsewhere(field);}
        boolean valid(){
            for(int i=0;i<masks.length;i++)if(malformed[i]||conflicts(i)!=0)return false;
            return true;
        }
    }

    // A conflicting card already selected in this field must remain
    // deselectable; after removal it cannot be selected again.
    static boolean toggleEnabled(long elsewhere,int card,boolean selected){
        return selected||(elsewhere&(1L<<card))==0;
    }
}
