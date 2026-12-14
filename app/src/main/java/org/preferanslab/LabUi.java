package org.preferanslab;

import android.content.Context;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Shared menu, form and report controls using the existing table palette. */
final class LabUi {
    static final int ACCENT = 0xff24634d, BORDER = 0xff8e7650;
    private static final String LANGUAGE = "interface_language_v1";

    private LabUi() {}

    static boolean english(Context context) {
        return "en".equals(context.getSharedPreferences(LANGUAGE,0).getString("locale","ru"));
    }

    static void selectLanguage(Context context,boolean english) {
        context.getSharedPreferences(LANGUAGE,0).edit().putString("locale",english?"en":"ru").apply();
    }

    static String text(Context context,String russian,String english) {
        return english(context)?english:russian;
    }

    static int dp(Context context,int n) {
        return Math.round(n*context.getResources().getDisplayMetrics().density);
    }

    static GradientDrawable background(Context c,int color,int border) {
        GradientDrawable bg=new GradientDrawable();
        bg.setColor(color);
        bg.setCornerRadius(dp(c,12));
        if(border!=0)bg.setStroke(dp(c,1),border);
        return bg;
    }

    static ScrollView scroll(Context c) {
        ScrollView scroll=new ScrollView(c);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(TableActivity.NAVY);
        scroll.setOnApplyWindowInsetsListener((view,insets)->{
            view.setPadding(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),
                    insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());
            return insets;
        });
        return scroll;
    }

    static LinearLayout column(Context c) {
        LinearLayout layout=new LinearLayout(c);
        layout.setOrientation(LinearLayout.VERTICAL);
        return layout;
    }

    static LinearLayout panel(LinearLayout owner) {
        Context c=owner.getContext();
        LinearLayout layout=column(c);
        layout.setPadding(dp(c,14),dp(c,10),dp(c,14),dp(c,12));
        layout.setBackground(background(c,TableActivity.PANEL,0xff42566d));
        LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(-1,-2);
        params.topMargin=dp(c,10);
        owner.addView(layout,params);
        return layout;
    }

    static TextView label(LinearLayout owner,String text,int size,int color) {
        Context c=owner.getContext();
        TextView view=new TextView(c);
        view.setText(text);
        view.setTextSize(size);
        view.setTextColor(color);
        view.setPadding(0,dp(c,6),0,dp(c,4));
        owner.addView(view,new LinearLayout.LayoutParams(-1,-2));
        return view;
    }

    static TextView heading(LinearLayout owner,String text) {
        TextView view=label(owner,text,24,TableActivity.GOLD);
        view.setTypeface(Typeface.SERIF,Typeface.BOLD);
        if(android.os.Build.VERSION.SDK_INT>=28)view.setAccessibilityHeading(true);
        return view;
    }

    static Button button(LinearLayout owner,String title,Runnable run,boolean primary) {
        Context c=owner.getContext();
        Button button=new Button(c);
        button.setText(title);
        button.setTextColor(TableActivity.IVORY);
        button.setTextSize(16);
        button.setAllCaps(false);
        button.setSingleLine(false);
        button.setMaxLines(Integer.MAX_VALUE);
        button.setEllipsize(null);
        button.setGravity(Gravity.CENTER);
        button.setMinimumHeight(dp(c,48));
        button.setMinHeight(dp(c,48));
        button.setPadding(dp(c,12),dp(c,9),dp(c,12),dp(c,9));
        button.setBackground(background(c,primary?ACCENT:TableActivity.PANEL,BORDER));
        LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(-1,-2);
        params.topMargin=dp(c,8);
        owner.addView(button,params);
        button.setOnClickListener(v->run.run());
        return button;
    }

    static void choiceText(TextView view,boolean selected) {
        view.setSingleLine(false);
        view.setMaxLines(Integer.MAX_VALUE);
        view.setEllipsize(null);
        view.setMinimumHeight(dp(view.getContext(),48));
        if(selected)view.setTextColor(TableActivity.GOLD);
        android.view.ViewGroup.LayoutParams params=view.getLayoutParams();
        if(params!=null)params.height=android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
    }

    static void associate(TextView caption,View field) {
        field.setId(View.generateViewId());
        caption.setLabelFor(field.getId());
        field.setContentDescription(caption.getText());
    }
}
