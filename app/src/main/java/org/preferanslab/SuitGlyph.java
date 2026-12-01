package org.preferanslab;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.text.SpannableString;
import android.text.Spanned;
import android.text.style.ReplacementSpan;

// Vector suit symbols, deliberately independent of the system emoji font.
final class SuitGlyph {
    private static final String SUITS="♠♥♦♣";
    private static final int[] FOUR={0xff20242c,0xffb32c39,0xff1d5aa8,0xff21804f};
    private static final Path[] SHAPES=makeShapes();
    private SuitGlyph(){}
    static int ink(int suit,boolean four){
        return four?FOUR[suit]:(suit==1||suit==2?FOUR[1]:FOUR[0]);
    }
    private static Path[] makeShapes(){
        Path spade=new Path();
        spade.moveTo(.5f,.04f);
        spade.cubicTo(.43f,.17f,.04f,.36f,.04f,.56f);
        spade.cubicTo(.04f,.80f,.33f,.88f,.46f,.68f);
        spade.cubicTo(.45f,.80f,.40f,.87f,.30f,.93f);
        spade.lineTo(.70f,.93f);
        spade.cubicTo(.60f,.87f,.55f,.80f,.54f,.68f);
        spade.cubicTo(.67f,.88f,.96f,.80f,.96f,.56f);
        spade.cubicTo(.96f,.36f,.57f,.17f,.5f,.04f);spade.close();
        Path heart=new Path();heart.moveTo(.5f,.94f);
        heart.cubicTo(.42f,.83f,.04f,.59f,.04f,.31f);
        heart.cubicTo(.04f,.07f,.34f,.01f,.5f,.23f);
        heart.cubicTo(.66f,.01f,.96f,.07f,.96f,.31f);
        heart.cubicTo(.96f,.59f,.58f,.83f,.5f,.94f);heart.close();
        Path diamond=new Path();diamond.moveTo(.5f,.03f);diamond.lineTo(.94f,.5f);
        diamond.lineTo(.5f,.97f);diamond.lineTo(.06f,.5f);diamond.close();
        Path club=new Path();
        club.addCircle(.5f,.25f,.225f,Path.Direction.CW);
        club.addCircle(.265f,.59f,.225f,Path.Direction.CW);
        club.addCircle(.735f,.59f,.225f,Path.Direction.CW);
        // Same winding as the lobes; non-zero fill unites them.
        club.moveTo(.39f,.48f);club.lineTo(.61f,.48f);
        club.cubicTo(.54f,.75f,.61f,.86f,.72f,.94f);
        club.lineTo(.28f,.94f);club.cubicTo(.39f,.86f,.46f,.75f,.39f,.48f);club.close();
        return new Path[]{spade,heart,diamond,club};
    }
    static void draw(Canvas canvas,int suit,RectF bounds,int color){
        Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);p.setColor(color);
        float size=Math.min(bounds.width(),bounds.height());
        if(size<=0)return;
        int saved=canvas.save();
        canvas.translate(bounds.centerX()-size/2,bounds.centerY()-size/2);
        canvas.scale(size,size);canvas.drawPath(SHAPES[suit],p);canvas.restoreToCount(saved);
    }
    // Preserve the actual Unicode text for accessibility, selection and UI tests.
    // Replace only the drawing of suit characters, not their meaning.
    static CharSequence text(String value){
        SpannableString s=new SpannableString(value);
        for(int i=0;i<value.length();i++){
            int suit=SUITS.indexOf(value.charAt(i));
            if(suit>=0)s.setSpan(new SymbolSpan(suit),i,i+1,Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
        }
        return s;
    }
    static final class SymbolSpan extends ReplacementSpan {
        private final int suit;
        SymbolSpan(int suit){this.suit=suit;}
        @Override public int getSize(Paint p,CharSequence text,int start,int end,Paint.FontMetricsInt fm){
            return (int)Math.ceil(p.getTextSize());
        }
        @Override public void draw(Canvas c,CharSequence text,int start,int end,float x,int top,int y,int bottom,Paint p){
            float size=p.getTextSize();
            Paint.FontMetrics f=p.getFontMetrics();
            float center=y+(f.ascent+f.descent)/2;
            SuitGlyph.draw(c,suit,new RectF(x,center-size/2,x+size,center+size/2),p.getColor());
        }
    }
}
