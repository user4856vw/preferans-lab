package org.preferanslab;

import android.content.Context;
import android.content.SharedPreferences;

/** Shared table preferences, retaining the keys written by earlier releases. */
final class TableSettings {
    static final int MIN_AUTO_DELAY = 500, MAX_AUTO_DELAY = 10000;
    static final int[] AUTO_STEP_MS = {500, 550, 600};
    static final int[] AUTO_TRICK_MS = {500, 850, 1200};
    static final int[] TRICK_MS = {350, 850, 1500};
    static final int[] FELTS = {0xff164936, 0xff22465f, 0xff633641};

    final boolean grouped, four, openMisere, autoForced, autoEquivalent, showAutoWarning, pinAnalysis;
    final int samples, rankMode, felt, trickDelay, autoSpeed, customAutoDelay, adviceMode;
    final String suits;
    final boolean[] revealUnplayed = new boolean[3];

    static SharedPreferences preferences(Context context) {
        return context.getSharedPreferences("table", Context.MODE_PRIVATE);
    }

    static String revealKey(int profile) { return "reveal_unplayed_" + profile; }

    TableSettings(Context context) {
        SharedPreferences prefs = preferences(context);
        grouped = prefs.getBoolean("grouped", true);
        four = prefs.getBoolean("four", true);
        openMisere = prefs.getBoolean("open", true);
        autoForced = prefs.getBoolean("auto_forced", true);
        autoEquivalent = prefs.getBoolean("auto_equivalent", false);
        showAutoWarning = !prefs.getBoolean(TableActivity.AUTO_ACK, false);
        pinAnalysis = prefs.getBoolean("pin_analysis", false);
        samples = prefs.getInt("samples", 32);
        rankMode = clamp(prefs.getInt("rankMode", prefs.getBoolean("ascending", false) ? 1 : 0), 2);
        felt = prefs.getInt("felt", FELTS[0]);
        trickDelay = prefs.getInt("trickDelay", TRICK_MS[1]);
        autoSpeed = clamp(prefs.getInt("auto_speed", 1), AUTO_STEP_MS.length - 1);
        int delay = prefs.getInt("auto_delay_ms", 0);
        customAutoDelay = delay >= MIN_AUTO_DELAY && delay <= MAX_AUTO_DELAY ? delay : 0;
        adviceMode = clamp(prefs.getInt(TableActivity.AUTO_ADVICE_MODE, TableActivity.ADVICE_FULL), TableActivity.ADVICE_FULL);
        String order = prefs.getString("suits", "0123");
        suits = order != null && order.matches("[0-3]{4}") && order.chars().distinct().count() == 4 ? order : "0123";
        for (int i = 0; i < revealUnplayed.length; i++) revealUnplayed[i] = prefs.getBoolean(revealKey(i), false);
    }

    private static int clamp(int value, int maximum) { return Math.max(0, Math.min(maximum, value)); }
}
