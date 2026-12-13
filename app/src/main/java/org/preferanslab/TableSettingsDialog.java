package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.SharedPreferences;
import android.view.View;
import android.view.ViewGroup;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

final class TableSettingsDialog {
    private static final String[] SUITS = {"♠", "♥", "♦", "♣"};
    private static final int INTERVAL_STEP = 500;
    private final Activity activity;
    private final TableSettings original;
    private final LinearLayout body;

    private TableSettingsDialog(Activity activity) {
        this.activity = activity;
        original = new TableSettings(activity);
        body = new LinearLayout(activity);
        body.setOrientation(LinearLayout.VERTICAL);
        float density = activity.getResources().getDisplayMetrics().density;
        int margin = Math.round(14 * density), padding = Math.round(5 * density);
        body.setPadding(margin, padding, margin, padding);
    }

    static AlertDialog show(Activity activity, int preferredProfile, Runnable saved) {
        return new TableSettingsDialog(activity).show(preferredProfile, saved);
    }

    private AlertDialog show(int preferredProfile, Runnable saved) {
        CheckBox grouping = check(0, tr("group", "Группировать масти"), original.grouped);
        Spinner rank = choose(0, tr("card_order", "Порядок карт"), original.rankMode,
                tr("descending", "От туза к семёрке"), tr("ascending", "От семёрки к тузу"), tr("dealt", "Как сданы"));
        CheckBox colors = check(R.id.settings_four, tr("four", "Четыре цвета мастей"), original.four);
        CheckBox expose = check(R.id.settings_open_misere,
                tr("open_defence_next", "Мизер: открытые карты вистующих (со следующей раздачи)"), original.openMisere);
        CheckBox forced = check(0, tr("auto_forced", "Автоматически выполнять обязательные ходы"), original.autoForced);
        CheckBox equivalent = check(R.id.settings_equivalent,
                tr("auto_equivalent", "Автоматически выбирать случайную карту из равноценных"), original.autoEquivalent);
        String adviceLabel = tr("auto_advice", "Подсказчик в режиме «Авто»");
        label(adviceLabel, 13);
        Spinner advice = choose(R.id.settings_auto_advice, adviceLabel, original.adviceMode,
                tr("auto_advice_off", "Не показывать"), tr("auto_advice_action", "Показывать рекомендуемое действие"),
                tr("auto_advice_full", "Показывать рекомендацию с обоснованием"));
        CheckBox warning = check(0, tr("show_auto_warning", "Показывать предупреждение перед режимом «Авто»"),
                original.showAutoWarning);
        String conventionLabel = tr("reveal_convention", "Раскрытие расклада · конвенция");
        label(conventionLabel, 13);
        Spinner profile = choose(R.id.settings_reveal_profile, conventionLabel, preferredProfile,
                tr("sochi", "Сочи"), tr("rostov", "Ростов"), tr("leningrad", "Ленинград"));
        boolean[] revealChoices = original.revealUnplayed.clone();
        CheckBox reveal = check(R.id.settings_reveal_unplayed,
                "Показывать расклад без виста (со следующей раздачи)", revealChoices[preferredProfile]);
        // The spinner's callback also runs during layout. Use the displayed
        // convention for writes until the newly selected row is bound.
        int[] displayedProfile = {preferredProfile};
        onSelection(profile, index -> {
            revealChoices[displayedProfile[0]] = reveal.isChecked();
            displayedProfile[0] = index;
            reveal.setChecked(revealChoices[index]);
        });

        List<String> orders = new ArrayList<>(), examples = new ArrayList<>();
        for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) for (int c = 0; c < 4; c++) for (int d = 0; d < 4; d++) {
            if (a == b || a == c || a == d || b == c || b == d || c == d) continue;
            orders.add("" + a + b + c + d);
            examples.add(SUITS[a] + " " + SUITS[b] + " " + SUITS[c] + " " + SUITS[d]);
        }
        Spinner suit = choose(0, tr("suit_order", "Порядок мастей"), orders.indexOf(original.suits), examples.toArray(new String[0]));

        int originalBudget = AnalysisBudget.index(original.samples);
        String budgetLabel = tr("analysis_depth", "Глубина анализа");
        label(budgetLabel, 14);
        Spinner budget = choose(R.id.settings_budget, budgetLabel, originalBudget, AnalysisBudget.labels(true));
        TextView explanation = label(AnalysisBudget.explanation(originalBudget, true, false), 12);
        onSelection(budget, index -> explanation.setText(AnalysisBudget.explanation(index, true, false)));
        label(tr("analysis_depth_note", "Для выборочного анализа ходов; в небольших позициях возможен полный перебор. Торговля и распасовка пока используют отдельные алгоритмы."), 12);

        int originalTrick = original.trickDelay == 350 ? 0 : original.trickDelay == 1500 ? 2 : 1;
        String trickLabel = tr("trick_delay", "Пауза после взятки");
        label(trickLabel, 13);
        Spinner trick = choose(0, trickLabel, originalTrick, tr("speed_fast", "Быстро · 350 мс"),
                tr("speed_normal", "Обычно · 850 мс"), tr("speed_slow", "Медленно · 1500 мс"));
        String speedLabel = tr("auto_speed", "Скорость автоматической игры");
        label(speedLabel, 13);
        Spinner speed = choose(R.id.settings_speed, speedLabel, original.autoSpeed,
                tr("auto_fast", "Быстро"), tr("auto_normal", "Обычно"), tr("auto_slow", "Медленно"));
        String customLabel = tr("auto_custom_delay", "Задать интервал авто");
        CheckBox useCustom = check(0, customLabel, original.customAutoDelay != 0);
        TextView interval = label("", 14);
        SeekBar custom = new SeekBar(activity);
        custom.setContentDescription(customLabel);
        custom.setMax((TableSettings.MAX_AUTO_DELAY - TableSettings.MIN_AUTO_DELAY) / INTERVAL_STEP);
        int milliseconds = original.customAutoDelay == 0 ? TableSettings.AUTO_STEP_MS[original.autoSpeed] : original.customAutoDelay;
        int originalProgress = Math.round((milliseconds - TableSettings.MIN_AUTO_DELAY) / (float) INTERVAL_STEP);
        custom.setProgress(originalProgress);
        body.addView(custom);
        Runnable showTiming = () -> {
            int visibility = useCustom.isChecked() ? View.VISIBLE : View.GONE;
            custom.setVisibility(visibility);
            interval.setVisibility(visibility);
            interval.setText(String.format(Locale.getDefault(), "%.1f %s", 0.5 + custom.getProgress() * 0.5, tr("seconds_abbr", "с")));
        };
        useCustom.setOnCheckedChangeListener((view, checked) -> showTiming.run());
        custom.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar bar, int progress, boolean user) { showTiming.run(); }
            public void onStartTrackingTouch(SeekBar bar) {}
            public void onStopTrackingTouch(SeekBar bar) {}
        });
        showTiming.run();

        int originalSurface = original.felt == TableSettings.FELTS[1] ? 1 : original.felt == TableSettings.FELTS[2] ? 2 : 0;
        String surfaceLabel = tr("table_skin", "Оформление стола");
        label(surfaceLabel, 13);
        Spinner surface = choose(R.id.settings_surface, surfaceLabel, originalSurface,
                tr("green", "Зелёный"), tr("blue", "Синий"), tr("wine", "Бордовый"));
        TextView build = label("Preferans Lab " + BuildConfig.VERSION_NAME + "\nRevision: " + BuildConfig.SOURCE_REVISION, 12);
        build.setId(R.id.settings_build_identity);
        build.setTextIsSelectable(true);
        ScrollView scroll = new ScrollView(activity);
        scroll.setId(R.id.settings_scroll);
        scroll.addView(body);
        AlertDialog dialog = new AlertDialog.Builder(activity).setTitle(tr("settings", "Настройки")).setView(scroll)
                .setPositiveButton(tr("save", "Сохранить"), null).setNegativeButton(tr("cancel", "Отмена"), null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> {
            int chosenBudget = budget.getSelectedItemPosition();
            int chosenTrick = trick.getSelectedItemPosition();
            int chosenSurface = surface.getSelectedItemPosition();
            int customMs = useCustom.isChecked() ? TableSettings.MIN_AUTO_DELAY + INTERVAL_STEP * custom.getProgress() : 0;
            if (original.customAutoDelay != 0 && useCustom.isChecked() && originalProgress == custom.getProgress())
                customMs = original.customAutoDelay;
            // Opening an editor or changing speed alone must preserve legacy values and the analysis budget.
            SharedPreferences.Editor edit = TableSettings.preferences(activity).edit()
                    .putBoolean("grouped", grouping.isChecked()).putInt("rankMode", rank.getSelectedItemPosition())
                    .putBoolean("four", colors.isChecked()).putBoolean("open", expose.isChecked())
                    .putString("suits", orders.get(suit.getSelectedItemPosition()))
                    .putInt("samples", chosenBudget == originalBudget ? original.samples : AnalysisBudget.count(chosenBudget))
                    .putInt("felt", chosenSurface == originalSurface ? original.felt : TableSettings.FELTS[chosenSurface])
                    .putInt("trickDelay", chosenTrick == originalTrick ? original.trickDelay : TableSettings.TRICK_MS[chosenTrick])
                    .putInt("auto_speed", speed.getSelectedItemPosition()).putInt("auto_delay_ms", customMs)
                    .putInt(TableActivity.AUTO_ADVICE_MODE, advice.getSelectedItemPosition())
                    .putBoolean("auto_forced", forced.isChecked()).putBoolean("auto_equivalent", equivalent.isChecked())
                    .putBoolean(TableActivity.AUTO_ACK, !warning.isChecked());
            revealChoices[displayedProfile[0]] = reveal.isChecked();
            for (int i = 0; i < revealChoices.length; i++)
                if (revealChoices[i] != original.revealUnplayed[i]) edit.putBoolean(TableSettings.revealKey(i), revealChoices[i]);
            if (!edit.commit()) {
                Toast.makeText(activity, tr("settings_save_failed", "Не удалось сохранить настройки"), Toast.LENGTH_LONG).show();
                return;
            }
            saved.run();
            dialog.dismiss();
        });
        return dialog;
    }

    private String tr(String key, String fallback) {
        return activity.getSharedPreferences("words", Activity.MODE_PRIVATE).getString(key, fallback);
    }

    private TextView label(String text, int size) {
        TextView view = new TextView(activity);
        view.setText(text);
        view.setTextSize(size);
        body.addView(view);
        return view;
    }

    private CheckBox check(int id, String text, boolean checked) {
        CheckBox view = new CheckBox(activity);
        if (id != 0) view.setId(id);
        view.setText(text);
        view.setChecked(checked);
        body.addView(view);
        return view;
    }

    private Spinner choose(int id, String name, int current, String... options) {
        Spinner view = new Spinner(activity, Spinner.MODE_DIALOG);
        if (id != 0) view.setId(id);
        view.setPrompt(name);
        view.setContentDescription(name);
        view.setAdapter(new ArrayAdapter<String>(activity, android.R.layout.simple_spinner_dropdown_item, options) {
            @Override public View getView(int position, View recycled, ViewGroup parent) {
                return wrap(super.getView(position, recycled, parent));
            }
            @Override public View getDropDownView(int position, View recycled, ViewGroup parent) {
                return wrap(super.getDropDownView(position, recycled, parent));
            }
            private View wrap(View item) {
                TextView text = (TextView) item;
                text.setSingleLine(false);
                text.setHorizontallyScrolling(false);
                text.setEllipsize(null);
                return text;
            }
        });
        view.setSelection(current);
        body.addView(view);
        return view;
    }

    private static void onSelection(Spinner view, java.util.function.IntConsumer listener) {
        view.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
            public void onNothingSelected(AdapterView<?> parent) {}
            public void onItemSelected(AdapterView<?> parent, View item, int position, long id) { listener.accept(position); }
        });
    }
}
