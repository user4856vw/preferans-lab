package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.text.InputFilter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.util.List;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

/** Private catalogue, read-only inspection, and the portable file picker. */
public final class DealArchiveActivity extends Activity {
    private static final int IMPORT = 1;
    private static final int DIRECTORY = 2;
    static final String EXPORT_PAYLOAD = "portable_export_payload";
    static final String EXPORT_TITLE = "portable_export_title";
    private static final String[] SUITS = {"♠", "♥", "♦", "♣"};
    private static final String[] RANKS = {"A", "K", "Q", "J", "10", "9", "8", "7"};
    private DealArchive archive;
    private LinearLayout body;
    private ScrollView scroll;
    private String selected;
    private DealArchive.Replay replay;
    private PortableStorage storage;
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private byte[] pendingFile;
    private String pendingName;
    private boolean working;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        archive = new DealArchive(this);
        storage = new PortableStorage(this);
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
        if (state != null) {
            selected = state.getString("entry");
            pendingFile = state.getByteArray("pendingFile");
            pendingName = state.getString("pendingName");
        }
        if (selected == null) catalogue(); else showEntry();
        if (state == null && getIntent().hasExtra(EXPORT_PAYLOAD))
            showFilename(getIntent().getByteArrayExtra(EXPORT_PAYLOAD), getIntent().getStringExtra(EXPORT_TITLE));
    }

    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putString("entry", selected);
        state.putByteArray("pendingFile", pendingFile);
        state.putString("pendingName", pendingName);
    }

    @Override public void onBackPressed() {
        if (selected == null) super.onBackPressed();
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
        replay = null;
        body.removeAllViews();
        label(tr("archive", "Архив раздач"), 24);
        label(tr("archive_location", "На этом устройстве · Архив приложения"), 16);
        button(tr("import_deal", "Загрузить файл раздачи"), this::pickFile);
        label(tr("archive_import_note", "Файлы открываются только в Учебном столе. Текущая пуля хранится отдельно в приложении."), 14);
        List<DealArchive.Entry> entries = archive.list();
        if (entries.isEmpty()) label(tr("archive_empty", "Сохранённых раздач пока нет."), 16);
        for (DealArchive.Entry entry : entries)
            button(entry.title + (entry.contract.isEmpty() ? "" : " · " + entry.contract), () -> open(entry.id));
        button(tr("menu", "Меню"), this::finish);
        scroll.scrollTo(0, 0);
    }

    private void open(String id) {
        selected = id;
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
            label(tr("archive_inspection", "Просмотр завершённой раздачи"), 16);
            if (replay != null) {
                button(tr("archive_train", "Тренировка по раздаче"), () -> startTraining(entry.id));
                button(tr("archive_training_options", "Тренировка · место и видимость"), () ->
                    startActivity(new Intent(this,TrainingSetupActivity.class).putExtra(TrainingSetupActivity.ARCHIVE_ENTRY,entry.id)));
                button(tr("export_file", "Сохранить в файл…"), () -> export(entry));
            }
            button(tr("rename_deal", "Переименовать раздачу"), () -> rename(entry));
            button(tr("delete_deal", "Удалить раздачу"), () -> confirmDelete(entry));
            if (replay == null) {
                label(tr("archive_unrevealed", "Раздача завершена без розыгрыша. Расклад закрыт настройками игры."), 16);
            } else {
                hands(replay.original);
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
            button(tr("back_to_archive", "К списку раздач"), this::catalogue);
        } catch (JSONException | IllegalArgumentException | ArithmeticException e) {
            error(tr("archive_unreadable", "Не удалось прочитать раздачу."));
            catalogue();
        }
    }

    private void startTraining(String id) {
        startActivity(new Intent(this, TableActivity.class).putExtra(TableActivity.ARCHIVE_ID, id));
    }

    private void hands(long[] original) {
        for (int seat = 0; seat < 3; seat++) {
            int order = (seat - replay.first + 3) % 3 + 1;
            String declarer = seat == replay.declarer ? " · " + tr("declarer_short", "Играет") : "";
            label(seat(seat) + " · " + order + "-я рука" + declarer, 16);
            label(cards(original[seat]), 18);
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

    private void export(DealArchive.Entry entry) {
        try {
            PortableDeal file = PortableDeal.original(entry);
            showFilename(file.encode(), file.title);
        } catch (IOException | JSONException | IllegalArgumentException | ArithmeticException e) {
            error(tr("archive_export_failed", "Не удалось подготовить файл раздачи."));
        }
    }

    private void showFilename(byte[] bytes, String title) {
        if (working || bytes == null || bytes.length > PortableDeal.MAX_BYTES) return;
        Uri directory = storage.remembered();
        EditText name = new EditText(this);
        name.setSingleLine();
        name.setContentDescription(tr("file_name", "Имя файла"));
        name.setId(R.id.portable_filename);
        // Archive titles are not filesystem names. Leave the suggested name editable.
        name.setText(title == null ? "Preferans Lab" : title.replace('/', '−').replace('\\', '−'));
        name.selectAll();
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle(tr("export_file", "Сохранить в файл…"))
                .setMessage(directory == null ? tr("select_export_folder", "Укажите имя файла, затем выберите папку.") : directory.toString())
                .setView(name).setPositiveButton(directory == null ? tr("choose_folder", "Выбрать папку") : tr("save", "Сохранить"), null)
                .setNeutralButton(directory == null ? null : tr("choose_other_folder", "Другая папка"), null)
                .setNegativeButton(tr("cancel", "Отмена"), null).show();
        Consumer<Uri> next = target -> {
            try {
                pendingName = PortableStorage.filename(name.getText().toString());
            } catch (PortableStorage.FilenameTooLong tooLong) {
                name.setError(String.format(tr("file_name_too_long", "Укоротите имя. Лимит с расширением .json — %d."),
                        PortableStorage.MAX_FILENAME_LENGTH));
                return;
            } catch (IOException invalid) {
                name.setError(tr("invalid_file_name", "Укажите имя без разделителей пути и служебных символов. Не начинайте имя с точки."));
                return;
            }
            pendingFile = bytes;
            dialog.dismiss();
            if (target == null) pickDirectory(); else writeFile(target, 0);
        };
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> next.accept(directory));
        if (directory != null) dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v -> next.accept(null));
    }

    private void pickFile() {
        launchPicker(new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE), IMPORT);
    }

    private void pickDirectory() {
        launchPicker(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE).addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_WRITE_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION
                | Intent.FLAG_GRANT_PREFIX_URI_PERMISSION), DIRECTORY);
    }

    private void launchPicker(Intent picker, int request) {
        if (working) return;
        try { startActivityForResult(picker, request); }
        catch (android.content.ActivityNotFoundException e) {
            pendingFile = null;
            pendingName = null;
            error(tr("storage_unavailable", "Системный выбор файлов недоступен. Архив приложения остаётся доступен."));
        }
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (request != IMPORT && request != DIRECTORY) return;
        if (result != RESULT_OK || data == null || data.getData() == null) {
            pendingFile = null;
            pendingName = null;
            return;
        }
        Uri uri = data.getData();
        if (request == IMPORT) {
            run(() -> {
                JSONObject document=storage.readDocument(uri);
                if(TrainingScenario.SCHEMA.equals(document.optString("schema"))){
                    TrainingScenario position=TrainingScenario.fromPortable(document);
                    position.save(this,"collection:"+java.util.UUID.randomUUID());
                    return new Intent(this,TableActivity.class).putExtra(TrainingScenario.EXTRA,position.document().toString());
                }
                String id=archive.importPortable(PortableDeal.decodeDocument(document));
                return new Intent(this,TableActivity.class).putExtra(TableActivity.ARCHIVE_ID,id);
            }, intent->{
                String id=intent.getStringExtra(TableActivity.ARCHIVE_ID);
                if(id!=null)open(id);
                startActivity(intent);
            }, ignored -> error(tr("archive_import_failed", "Не удалось загрузить файл раздачи.")));
        } else writeFile(uri, data.getFlags());
    }

    private void writeFile(Uri directory, int flags) {
        byte[] file = pendingFile;
        String name = pendingName;
        pendingFile = null;
        pendingName = null;
        if (file == null || name == null) return;
        run(() -> {
            String folder = storage.location(directory);
            Uri saved = storage.publish(directory, name, file);
            if (flags != 0) storage.remember(directory, flags);
            return name + "\n" + folder + "\n" + saved;
        }, location -> new AlertDialog.Builder(this).setTitle(tr("file_saved", "Файл сохранён"))
                .setMessage(location).setPositiveButton(tr("close", "Закрыть"), null).show(), failure -> {
            if (failure instanceof SecurityException) storage.forget(directory);
            String reason = failure instanceof PortableStorage.NameConflict ?
                    tr("file_exists", "Файл с таким именем уже существует. Выберите другое имя.") :
                    failure instanceof PortableStorage.UnconfirmedPublication ?
                        tr("export_unconfirmed", "Не удалось подтвердить публикацию. Проверьте содержимое папки перед повтором.") :
                        tr("export_location_failed", "Запись недоступна. Выберите другую папку с доступом на запись.");
            new AlertDialog.Builder(this).setMessage(reason).setNegativeButton(tr("cancel", "Отмена"), null)
                    .setPositiveButton(tr("retry_export_location", "Выбрать имя и папку"), (d, w) -> showFilename(file, name)).show();
        });
    }

    private <T> void run(java.util.concurrent.Callable<T> operation, Consumer<T> completed, Consumer<Exception> failed) {
        if (working) return;
        working = true;
        worker.execute(() -> {
            try {
                T result = operation.call();
                runOnUiThread(() -> {
                    working = false;
                    if (!isDestroyed() && !isFinishing()) completed.accept(result);
                });
            } catch (Exception failure) {
                runOnUiThread(() -> {
                    working = false;
                    if (!isDestroyed() && !isFinishing()) failed.accept(failure);
                });
            }
        });
    }

    @Override protected void onDestroy() {
        worker.shutdown();
        super.onDestroy();
    }

    private void error(String message) { Toast.makeText(this, message, Toast.LENGTH_LONG).show(); }
}
