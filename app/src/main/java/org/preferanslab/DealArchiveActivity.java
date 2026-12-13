package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.os.Bundle;
import android.text.InputFilter;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/** Completed-deal catalogue and explicit open-card training. */
public final class DealArchiveActivity extends Activity {
    private static final int IMPORT = 1;
    private static final int MAX_SHARE_BYTES = 256 * 1024;
    private static final String[] SUITS = {"♠", "♥", "♦", "♣"};
    private static final String[] RANKS = {"A", "K", "Q", "J", "10", "9", "8", "7"};
    private DealArchive archive;
    private LinearLayout body;
    private ScrollView scroll;
    private String selected;
    private boolean training;
    private DealArchive.Replay replay;
    private final ArrayList<Integer> variation = new ArrayList<>();
    private int cursor;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        archive = new DealArchive(this);
        scroll = new ScrollView(this);
        scroll.setBackgroundColor(TableActivity.NAVY);
        scroll.setFillViewport(true);
        // Keep navigation and cards reachable below cutouts and system bars on API 35.
        scroll.setOnApplyWindowInsetsListener((view, insets) -> {
            view.setPadding(insets.getSystemWindowInsetLeft(), insets.getSystemWindowInsetTop(),
                    insets.getSystemWindowInsetRight(), insets.getSystemWindowInsetBottom());
            return insets;
        });
        body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        int padding = Math.round(16 * getResources().getDisplayMetrics().density);
        body.setPadding(padding, padding, padding, padding);
        scroll.addView(body);
        setContentView(scroll);
        if (state != null && state.getString("entry") != null) {
            selected = state.getString("entry");
            training = state.getBoolean("training");
            ArrayList<Integer> moves = state.getIntegerArrayList("variation");
            if (moves != null) variation.addAll(moves);
            cursor = state.getInt("cursor");
            showEntry();
        } else catalogue();
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putString("entry", selected);
        state.putBoolean("training", training);
        state.putIntegerArrayList("variation", new ArrayList<>(variation));
        state.putInt("cursor", cursor);
    }

    @Override public void onBackPressed() {
        if (selected == null) super.onBackPressed();
        else if (training) leaveTraining();
        else catalogue();
    }

    private String tr(String key, String fallback) {
        return getSharedPreferences("words", MODE_PRIVATE).getString(key, fallback);
    }

    private void label(CharSequence text, int size) {
        TextView label = new TextView(this);
        label.setTextColor(TableActivity.IVORY);
        label.setTextSize(size);
        label.setText(text);
        body.addView(label);
    }

    private void button(String text, Runnable click) {
        Button button = new Button(this);
        button.setAllCaps(false);
        button.setText(text);
        button.setOnClickListener(v -> click.run());
        body.addView(button, new LinearLayout.LayoutParams(-1, -2));
    }

    private void catalogue() {
        selected = null;
        training = false;
        replay = null;
        body.removeAllViews();
        label(tr("archive", "Архив раздач"), 24);
        button(tr("import_deal", "Загрузить файл раздачи"), this::pickFile);
        List<DealArchive.Entry> entries = archive.list();
        if (entries.isEmpty()) label(tr("archive_empty", "Сохранённых раздач пока нет."), 16);
        for (DealArchive.Entry entry : entries)
            button(entry.title + (entry.contract.isEmpty() ? "" : " · " + entry.contract), () -> open(entry.id, false));
        button(tr("menu", "Меню"), this::finish);
        scroll.scrollTo(0, 0);
    }

    private void open(String id, boolean asTraining) {
        selected = id;
        training = asTraining;
        variation.clear();
        cursor = 0;
        replay = null;
        showEntry();
        scroll.scrollTo(0, 0);
    }

    private void showEntry() {
        try {
            DealArchive.Entry entry = archive.read(selected);
            if (replay == null) replay = DealArchive.Replay.fromEntry(entry);
            body.removeAllViews();
            label(entry.title + (entry.contract.isEmpty() ? "" : " · " + entry.contract), 24);
            if (training && replay != null && !replay.unplayed) {
                showTraining();
                return;
            }
            training = false;
            label(tr("archive_inspection", "Просмотр завершённой раздачи"), 16);
            if (replay != null && !replay.unplayed)
                button(tr("archive_train", "Тренировка по раздаче"), () -> open(entry.id, true));
            button(tr("rename_deal", "Переименовать раздачу"), () -> rename(entry));
            button(tr("delete_deal", "Удалить раздачу"), () -> confirmDelete(entry));
            if (replay == null) {
                label(tr("archive_unrevealed", "Раздача завершена без розыгрыша. Расклад закрыт настройками игры."), 16);
            } else {
                hands(replay.original, null);
                label(tr("talon", "Прикуп") + " · " + card(replay.talon[0]) + " " + card(replay.talon[1]), 16);
                if (replay.discard != 0) label(tr("discard", "Снос") + " · " + cards(replay.discard), 16);
                if (replay.unplayed) label(tr("unplayed_deal", "Контракт не разыгрывался."), 16);
                else {
                    label(tr("history", "История ходов"), 16);
                    for (int i = 0; i < replay.recorded.length; i += 3)
                        label((i / 3 + 1) + ". " + card(replay.recorded[i]) + " " + card(replay.recorded[i + 1])
                                + " " + card(replay.recorded[i + 2]), 16);
                }
            }
            button(tr("rename_deal", "Переименовать раздачу"), () -> rename(entry));
            button(tr("delete_deal", "Удалить раздачу"), () -> confirmDelete(entry));
            button(tr("back_to_archive", "К списку раздач"), this::catalogue);
        } catch (JSONException | IllegalArgumentException | ArithmeticException e) {
            error(tr("archive_unreadable", "Не удалось прочитать раздачу."));
            catalogue();
        }
    }

    private void showTraining() throws JSONException {
        label(tr("archive_training", "Тренировка · открытые карты"), 16);
        JSONObject position = replay.at(variation.subList(0, cursor).stream().mapToInt(Integer::intValue).toArray());
        long legal = position.getLong("legal");
        int next = position.getInt("next");
        label(tr("move_number", "Ход") + " " + cursor + "/" + replay.recorded.length, 16);
        int forward = cursor < variation.size() ? variation.get(cursor) : recordedNext();
        if (cursor > 0) button(tr("step_back", "Назад на ход"), () -> { cursor--; showEntry(); });
        if (forward >= 0) button(tr("step_forward", "Вперёд на ход") + " · " + card(forward), () -> move(forward));
        if (cursor > 0) button(tr("start_replay", "К началу розыгрыша"), () -> { cursor = 0; showEntry(); });
        label(legal == 0 ? tr("deal_result", "Результат раздачи") : tr("next_player", "Сейчас ходит") + " · " + seat(next), 16);
        JSONArray table = position.getJSONArray("table"), tricks = position.getJSONArray("tricks");
        StringBuilder last = new StringBuilder();
        for (int i = 0; i < table.length(); i++) last.append(card(table.getInt(i))).append(' ');
        label(tr("tricks", "Взятки") + " · " + tricks.getInt(0) + " / " + tricks.getInt(1) + " / " + tricks.getInt(2), 16);
        if (last.length() != 0) label(tr("on_table", "На столе") + " · " + last, 16);
        hands(null, position.getJSONArray("hands"));
        for (int i = 0; i < 32; i++) {
            if ((legal & (1L << i)) == 0) continue;
            final int choice = i;
            button(tr("play_card", "Сыграть") + " " + card(choice), () -> move(choice));
        }
        button(tr("back_to_deal", "К просмотру раздачи"), this::leaveTraining);
        button(tr("back_to_archive", "К списку раздач"), this::catalogue);
    }

    private int recordedNext() {
        if (cursor >= replay.recorded.length) return -1;
        for (int i = 0; i < cursor; i++) if (variation.get(i) != replay.recorded[i]) return -1;
        return replay.recorded[cursor];
    }

    private void move(int card) {
        if (cursor >= variation.size() || variation.get(cursor) != card) {
            variation.subList(cursor, variation.size()).clear();
            variation.add(card);
        }
        cursor++;
        showEntry();
    }

    private void leaveTraining() { open(selected, false); }

    private void hands(long[] original, JSONArray position) throws JSONException {
        for (int seat = 0; seat < 3; seat++) {
            int order = (seat - replay.first + 3) % 3 + 1;
            String declarer = seat == replay.declarer ? " · " + tr("declarer_short", "Играет") : "";
            label(seat(seat) + " · " + order + "-я рука" + declarer, 16);
            label(cards(original == null ? position.getLong(seat) : original[seat]), 18);
        }
    }

    private String seat(int index) {
        return index == 0 ? tr("you", "Вы") : tr("opponent", "Соперник") + " " + index;
    }

    private static String card(int card) { return RANKS[card % 8] + SUITS[card / 8]; }

    private static String cards(long mask) {
        StringBuilder text = new StringBuilder();
        for (int i = 0; i < 32; i++) if ((mask & (1L << i)) != 0) text.append(card(i)).append("  ");
        return text.length() == 0 ? "—" : text.toString().trim();
    }

    private void rename(DealArchive.Entry entry) {
        EditText text = new EditText(this);
        text.setSingleLine();
        text.setFilters(new InputFilter[]{new InputFilter.LengthFilter(80)});
        text.setText(entry.title);
        text.selectAll();
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle(tr("rename_deal", "Переименовать раздачу"))
                .setView(text).setNegativeButton(tr("cancel", "Отмена"), null)
                .setPositiveButton(tr("save", "Сохранить"), null).show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> {
            if (text.getText().toString().trim().isEmpty()) {
                text.setError(tr("archive_title_required", "Укажите название"));
                return;
            }
            try {
                archive.rename(entry.id, text.getText().toString());
                dialog.dismiss();
                showEntry();
            } catch (JSONException | IllegalStateException e) {
                error(tr("archive_failed", "Не удалось сохранить раздачу."));
            }
        });
    }

    private void confirmDelete(DealArchive.Entry entry) {
        new AlertDialog.Builder(this).setTitle(tr("delete_deal", "Удалить раздачу"))
                .setMessage(entry.title)
                .setNegativeButton(tr("cancel", "Отмена"), null)
                .setPositiveButton(tr("delete", "Удалить"), (dialog, which) -> {
                    try {
                        archive.delete(entry.id);
                        catalogue();
                    } catch (IllegalStateException e) {
                        error(tr("archive_delete_failed", "Не удалось удалить раздачу."));
                    }
                }).show();
    }

    private void pickFile() {
        Intent picker = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*")
                .addCategory(Intent.CATEGORY_OPENABLE);
        startActivityForResult(picker, IMPORT);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != IMPORT || result != RESULT_OK || data == null || data.getData() == null) return;
        try (InputStream input = getContentResolver().openInputStream(data.getData())) {
            if (input == null) throw new IOException("missing file");
            ByteArrayOutputStream bytes = new ByteArrayOutputStream();
            byte[] buffer = new byte[8192];
            int count;
            while ((count = input.read(buffer)) != -1) {
                if (bytes.size() + count > MAX_SHARE_BYTES) throw new IOException("share exceeds size limit");
                bytes.write(buffer, 0, count);
            }
            open(archive.importCompleted(new JSONObject(new String(bytes.toByteArray(), StandardCharsets.UTF_8))), true);
        } catch (IOException | JSONException | IllegalArgumentException | IllegalStateException | ArithmeticException e) {
            error(tr("archive_import_failed", "Не удалось загрузить файл раздачи."));
        }
    }

    private void error(String message) { Toast.makeText(this, message, Toast.LENGTH_LONG).show(); }
}
