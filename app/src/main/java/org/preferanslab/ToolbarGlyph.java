package org.preferanslab;
import android.graphics.*;
import android.graphics.drawable.Drawable;

// Original, deliberately simple 24-unit vector drawings. No external icon assets.
final class ToolbarGlyph extends Drawable {
    static final int WIZARD=0,SCORE=1,STATS=2,SHARE=3,TRAIN=4;
    final int kind,color;final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    ToolbarGlyph(int kind,int color){this.kind=kind;this.color=color;}
    private void line(Canvas c,float x,float y,float a,float b){c.drawLine(x,y,a,b,p);}
    private void path(Canvas c,float... xy){Path a=new Path();a.moveTo(xy[0],xy[1]);for(int i=2;i<xy.length;i+=2)a.lineTo(xy[i],xy[i+1]);c.drawPath(a,p);}
    @Override public void draw(Canvas c){
        Rect r=getBounds();int save=c.save();c.translate(r.left,r.top);c.scale(r.width()/24f,r.height()/24f);
        p.setColor(color);p.setStrokeWidth(1.45f);p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeJoin(Paint.Join.ROUND);p.setStyle(Paint.Style.STROKE);
        switch(kind){
            case WIZARD:
                // Pointed hat, face, beard and a star, rather than a lamp.
                path(c,4,10,9,2,13,5,16,10);line(c,2,11,19,11);
                path(c,6,12,6,16,9,19,11,22,14,19,17,16,17,12);
                path(c,8,16,11,14,14,16);p.setStyle(Paint.Style.FILL);c.drawCircle(9,13,0.8f,p);c.drawCircle(14,13,0.8f,p);
                p.setStyle(Paint.Style.STROKE);line(c,21,2,21,8);line(c,18,5,24,5);break;
            case SCORE:
                // Three-seat traditional pulya ruling in miniature.
                c.drawRoundRect(new RectF(2,2,22,22),1.5f,1.5f,p);
                line(c,7,5,7,17);line(c,17,5,17,17);line(c,7,17,17,17);line(c,12,5,12,10);
                c.drawCircle(12,12,2,p);path(c,10.6f,13.4f,4,20);path(c,13.4f,13.4f,20,20);
                line(c,4.5f,5,4.5f,19);line(c,19.5f,5,19.5f,19);line(c,4.5f,19,19.5f,19);break;
            case STATS:
                p.setStyle(Paint.Style.FILL);c.drawRoundRect(new RectF(3,14,7,21),.8f,.8f,p);c.drawRoundRect(new RectF(10,9,14,21),.8f,.8f,p);c.drawRoundRect(new RectF(17,3,21,21),.8f,.8f,p);break;
            case SHARE:
                line(c,6,12,18,5);line(c,6,12,18,19);p.setStyle(Paint.Style.FILL);
                c.drawCircle(5,12,3,p);c.drawCircle(19,4,3,p);c.drawCircle(19,20,3,p);break;
            case TRAIN:
                // Brain with a barbell, readable as a silhouette at 18 dp.
                path(c,12,5,9,3,6,5,4,8,5,12,4,15,7,19,10,20,12,18,14,20,17,19,20,15,19,12,20,8,18,5,15,3,12,5);
                line(c,12,5,12,18);path(c,7,8,9,10,7,13);path(c,17,8,15,10,17,13);
                line(c,1,10,5,10);line(c,19,10,23,10);line(c,2,7,2,13);line(c,22,7,22,13);break;
        }c.restoreToCount(save);
    }
    @Override public void setAlpha(int a){}
    @Override public void setColorFilter(ColorFilter f){}
    @Override public int getOpacity(){return PixelFormat.TRANSLUCENT;}
}
