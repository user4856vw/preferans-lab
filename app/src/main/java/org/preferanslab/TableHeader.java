package org.preferanslab;

import android.content.Context;
import android.content.res.Configuration;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * Full-width table navigation. The context heading never competes with the
 * mode labels for horizontal space. Text wraps and rows grow instead of
 * reducing text size or silently clipping at larger system font scales.
 * Reflow only reparents existing controls; it cannot change the game.
 */
final class TableHeader extends LinearLayout {
    static final int NAV_TEXT_SP=14,HEADING_TEXT_SP=14,MIN_TARGET_DP=44;
    static final int NARROW_LANDSCAPE_DP=510;
    final LinearLayout tableBar,toolRow,combined;
    final Button home,play,train,hint;
    final TextView heading;
    boolean stacked;

    static boolean stackedFor(Configuration cfg){
        return cfg.orientation==Configuration.ORIENTATION_PORTRAIT||
            cfg.screenWidthDp<NARROW_LANDSCAPE_DP;
    }

    TableHeader(Context c,boolean competitive,Runnable menu,Runnable game,
                Runnable practice,Runnable hint,Runnable score,Runnable stats,
                Runnable share,Runnable settings){
        super(c);
        setOrientation(VERTICAL);
        tableBar=row();toolRow=row();combined=row();
        home=textButton("‹ "+tr("menu","Меню"),menu);
        play=textButton(tr("play_mode","Игра"),game);
        train=textButton(tr("practice_mode","Тренировка"),practice);
        play.setContentDescription(tr("play_mode","Игра"));
        train.setContentDescription(tr("practice_mode","Тренировка"));
        play.setSelected(competitive);train.setSelected(!competitive);
        play.setBackground(background(competitive?0xff24654d:TableActivity.PANEL,competitive?TableActivity.GOLD:0xff52647a));
        train.setBackground(background(!competitive?0xff24654d:TableActivity.PANEL,!competitive?TableActivity.GOLD:0xff52647a));
        tableBar.addView(home,new LayoutParams(0,LayoutParams.MATCH_PARENT,1.1f));
        tableBar.addView(play,new LayoutParams(0,LayoutParams.MATCH_PARENT,1.05f));
        tableBar.addView(train,new LayoutParams(0,LayoutParams.MATCH_PARENT,2.1f));
        heading=new TextView(c);
        heading.setTextColor(TableActivity.GOLD);heading.setTextSize(HEADING_TEXT_SP);
        heading.setGravity(Gravity.CENTER);heading.setSingleLine(false);
        heading.setMaxLines(Integer.MAX_VALUE);heading.setEllipsize(null);
        heading.setPadding(dp(4),dp(2),dp(4),dp(2));heading.setMinHeight(dp(24));
        this.hint=iconButton(ToolbarGlyph.WIZARD,tr("hint_title","Подсказка"),hint);
        addTool(this.hint);
        addTool(iconButton(ToolbarGlyph.SCORE,tr("pool_table","Пуля · гора · висты"),score));
        addTool(iconButton(ToolbarGlyph.STATS,tr("stats","Статистика"),stats));
        addTool(iconButton(ToolbarGlyph.SHARE,tr("share","Поделиться"),share));
        Button preferences=textButton("⚙",settings);
        preferences.setTextSize(20);
        preferences.setContentDescription(tr("settings","Настройки"));
        preferences.setTooltipText(tr("settings","Настройки"));
        addTool(preferences);
        configure(stackedFor(c.getResources().getConfiguration()));
    }

    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private String tr(String key,String fallback){return getContext().getSharedPreferences("words",0).getString(key,fallback);}
    private LinearLayout row(){
        LinearLayout l=new LinearLayout(getContext());l.setOrientation(HORIZONTAL);l.setGravity(Gravity.CENTER_VERTICAL);return l;
    }
    private GradientDrawable background(int color,int border){
        GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(7));d.setStroke(dp(1),border);return d;
    }
    private Button textButton(String label,Runnable action){
        Button b=new Button(getContext());
        b.setText(label);b.setAllCaps(false);b.setTextColor(TableActivity.IVORY);
        b.setTextSize(NAV_TEXT_SP);b.setSingleLine(false);b.setMaxLines(Integer.MAX_VALUE);b.setEllipsize(null);
        b.setGravity(Gravity.CENTER);
        b.setMinWidth(0);b.setMinimumWidth(0);b.setMinHeight(dp(MIN_TARGET_DP));b.setMinimumHeight(dp(MIN_TARGET_DP));
        b.setPadding(dp(4),dp(4),dp(4),dp(4));
        b.setBackground(background(TableActivity.PANEL,0xff52647a));
        b.setOnClickListener(v->action.run());return b;
    }
    private Button iconButton(int kind,String description,Runnable action){
        Button b=textButton("",action);b.setContentDescription(description);b.setTooltipText(description);
        // No phantom line of text below a vector-only action.
        b.setTextSize(1);b.setPadding(dp(2),dp(4),dp(2),dp(4));
        ToolbarGlyph icon=new ToolbarGlyph(kind,TableActivity.GOLD);icon.setBounds(0,0,dp(26),dp(26));
        b.setCompoundDrawables(null,icon,null,null);return b;
    }
    private void addTool(Button b){
        toolRow.addView(b,new LayoutParams(0,LayoutParams.MATCH_PARENT,1));
    }
    private static void detach(View v){
        if(v.getParent() instanceof ViewGroup)((ViewGroup)v.getParent()).removeView(v);
    }
    void configure(boolean stack){
        if(getChildCount()>0&&stacked==stack)return;
        stacked=stack;
        detach(tableBar);detach(toolRow);detach(heading);detach(combined);
        if(stack){
            addView(tableBar,new LayoutParams(LayoutParams.MATCH_PARENT,LayoutParams.WRAP_CONTENT));
            addView(heading,new LayoutParams(LayoutParams.MATCH_PARENT,LayoutParams.WRAP_CONTENT));
            addView(toolRow,new LayoutParams(LayoutParams.MATCH_PARENT,LayoutParams.WRAP_CONTENT));
        }else{
            combined.addView(tableBar,new LayoutParams(0,LayoutParams.WRAP_CONTENT,1));
            combined.addView(toolRow,new LayoutParams(5*dp(MIN_TARGET_DP),LayoutParams.WRAP_CONTENT));
            addView(combined,new LayoutParams(LayoutParams.MATCH_PARENT,LayoutParams.WRAP_CONTENT));
            addView(heading,new LayoutParams(LayoutParams.MATCH_PARENT,LayoutParams.WRAP_CONTENT));
        }
    }
}
