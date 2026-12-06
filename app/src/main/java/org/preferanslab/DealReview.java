package org.preferanslab;

import android.graphics.Canvas;
import android.graphics.RectF;
import android.view.Gravity;
import android.view.View;
import android.widget.*;
import org.json.*;
import java.util.ArrayList;

/** Read-only review, distinct from the live public model and decision worker.
 * Each heading and strip occupy separate measured vertical rows. Cards
 * wrap into further rows based on actual width; no overlay coordinates.
 */
final class DealReview extends ScrollView {
    final TableActivity table;
    final LinearLayout body;
    JSONObject distribution;
    boolean original=false;
    DealReview(TableActivity t){
        super(t);table=t;
        setFillViewport(false);setVerticalScrollBarEnabled(true);
        setBackground(t.bg(t.felt,0xffb2915b,12));
        body=t.vertical();body.setPadding(t.dp(10),t.dp(8),t.dp(10),t.dp(8));
        addView(body,new ScrollView.LayoutParams(-1,-2));setVisibility(GONE);
    }
    void clear(){
        distribution=null;original=false;body.removeAllViews();setVisibility(GONE);
    }
    void bind(JSONObject value){
        distribution=value;setVisibility(VISIBLE);build();
    }
    void build(){
        if(distribution==null)return;
        body.removeAllViews();setBackground(table.bg(table.felt,0xffb2915b,12));
        TextView title=table.label("Расклад завершённой раздачи",16,TableActivity.GOLD);
        title.setGravity(Gravity.CENTER);title.setPadding(0,0,0,table.dp(6));body.addView(title);
        long dead=distribution.optLong("discard");
        if(dead!=0){
            LinearLayout options=new LinearLayout(table);
            for(boolean before:new boolean[]{true,false}){
                Button b=table.button(before?"Исходный расклад":"После сноса",()->{original=before;build();});
                b.setSelected(original==before);b.setSingleLine(false);b.setMaxLines(Integer.MAX_VALUE);
                b.setMinHeight(table.dp(44));b.setMinimumHeight(table.dp(44));b.setEllipsize(null);
                if(original==before)b.setBackground(table.bg(0xff24654d,TableActivity.GOLD,7));
                options.addView(b,new LinearLayout.LayoutParams(0,-2,1));
            }body.addView(options,new LinearLayout.LayoutParams(-1,-2));
        }
        JSONArray hands=distribution.optJSONArray(original?"original":"after");
        JSONArray tricks=table.model.optJSONArray("tricks");
        for(int p:new int[]{1,2,0}){
            String role=table.declarer()==p?" · "+table.tr("declarer_short","Играет"):"";
            String count=distribution.optBoolean("unplayed")?"":" · "+tricks.optInt(p)+" "+table.tr("tricks","взяток");
            group(table.player(p)+role+count+"\n"+table.handPositionLabel(p),hands.optLong(p), "hand-"+p);
        }
        group(original||dead==0?table.tr("talon","Прикуп"):table.tr("discard","Снос"),
            original||dead==0?distribution.optLong("talon"):dead,"two");
        if(distribution.optBoolean("unplayed")){
            TextView note=table.label("Контракт не разыгрывался.",13,TableActivity.IVORY);body.addView(note);
        }
        if(table.competitive){
            TextView note=table.label("Раздача завершена. Запись не изменяется.",13,TableActivity.IVORY);body.addView(note);
        }
    }
    void group(String title,long mask,String id){
        TextView label=table.label(title,14,TableActivity.IVORY);
        label.setTag("review-label-"+id);
        label.setPadding(0,table.dp(9),0,table.dp(5));
        label.setSingleLine(false);label.setMaxLines(Integer.MAX_VALUE);label.setEllipsize(null);
        body.addView(label,new LinearLayout.LayoutParams(-1,-2));
        Strip strip=new Strip(table.sorted(mask,null));strip.setTag("review-strip-"+id);
        body.addView(strip,new LinearLayout.LayoutParams(-1,-2));
    }
    final class Face extends View {
        final int card;
        Face(int c){super(table);card=c;setContentDescription(table.cardName(c));setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);setClickable(false);setFocusable(false);}
        @Override protected void onDraw(Canvas c){
            if(getWidth()>2&&getHeight()>2)table.paintCard(c,new RectF(1,1,getWidth()-1,getHeight()-1),card,true,false);
        }
    }
    final class Strip extends android.view.ViewGroup {
        int columns,width,height,gap;
        Strip(ArrayList<Integer> cards){super(table);for(int c:cards)addView(new Face(c));}
        @Override protected void onMeasure(int ws,int hs){
            int available=MeasureSpec.getSize(ws);gap=table.dp(3);
            int count=getChildCount();
            columns=Math.max(1,Math.min(count,(available+gap)/(table.dp(42)+gap)));
            width=Math.max(1,Math.min(table.dp(56),(available-(columns-1)*gap)/columns));
            height=Math.round(width*1.35f);
            for(int i=0;i<count;i++)getChildAt(i).measure(MeasureSpec.makeMeasureSpec(width,MeasureSpec.EXACTLY),MeasureSpec.makeMeasureSpec(height,MeasureSpec.EXACTLY));
            int rows=(count+columns-1)/columns;
            setMeasuredDimension(available,Math.max(0,rows*(height+gap)-gap));
        }
        @Override protected void onLayout(boolean changed,int l,int t,int r,int b){
            for(int i=0;i<getChildCount();i++){
                int x=(i%columns)*(width+gap),y=(i/columns)*(height+gap);
                getChildAt(i).layout(x,y,x+width,y+height);
            }
        }
    }
}
