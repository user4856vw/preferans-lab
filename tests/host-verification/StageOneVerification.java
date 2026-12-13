package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.net.Uri;
import android.os.Bundle;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.Spinner;
import org.json.JSONObject;
import org.junit.After;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.shadows.ShadowAlertDialog;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import java.util.function.Predicate;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
public class StageOneVerification {
    private ActivityController<TableActivity> controller;

    @Before public void prepare() {
        LabApplication.resources = new DeviceResources(context());
        for (String store : new String[]{"table", "words", TableActivity.SESSION, TableActivity.SESSION + "_1",
                TableActivity.SESSION + "_2", DealArchive.STORE, "competitive_rounds_v1", "cardplay_stats_v1", "test-journal"})
            prefs(store).edit().clear().commit();
    }

    @After public void closeTable() {
        if (controller != null) {
            controller.pause().stop().destroy();
            controller = null;
        }
    }

    private static Context context() { return RuntimeEnvironment.getApplication(); }
    private static SharedPreferences prefs(String name) { return context().getSharedPreferences(name, 0); }
    private static void tick(long milliseconds) { Shadows.shadowOf(Looper.getMainLooper()).idleFor(milliseconds, TimeUnit.MILLISECONDS); }

    private static <T extends View> T find(View node, Class<T> type, Predicate<T> accept) {
        if (type.isInstance(node) && accept.test(type.cast(node))) return type.cast(node);
        if (node instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) node;
            for (int i = 0; i < group.getChildCount(); i++) {
                T found = find(group.getChildAt(i), type, accept);
                if (found != null) return found;
            }
        }
        return null;
    }

    private static void press(View root, String text) {
        Button button = find(root, Button.class, v -> text.contentEquals(v.getText()));
        assertNotNull("Button: " + text, button);
        assertTrue("Disabled: " + text, button.isEnabled());
        assertTrue(button.performClick());
    }

    private static AlertDialog openHomeSettings(HomeActivity home) {
        press(home.getWindow().getDecorView(), "Настройки");
        AlertDialog dialog = ShadowAlertDialog.getLatestAlertDialog();
        assertNotNull("The Home button must open the settings editor", dialog);
        assertNotNull("The Home dialog must contain the shared form", dialog.findViewById(R.id.settings_scroll));
        tick(1);
        return dialog;
    }

    private static void click(AlertDialog dialog, int action) {
        assertTrue(dialog.getButton(action).performClick());
        tick(1);
    }

    private TableActivity table(boolean competitive) {
        return table(new Intent(context(), TableActivity.class).putExtra("competitive", competitive));
    }

    private TableActivity table(Intent intent) {
        controller = Robolectric.buildActivity(TableActivity.class, intent).setup();
        return controller.get();
    }

    private static String checkpoint() { return prefs(TableActivity.SESSION).getString("state", null); }

    @Test public void freshHomeSettingsUseTheSharedFormWithoutStartingAGame() {
        try (ActivityController<HomeActivity> home = Robolectric.buildActivity(HomeActivity.class).setup()) {
            AlertDialog settings = openHomeSettings(home.get());
            assertNull(checkpoint());
            assertFalse(((CheckBox) settings.findViewById(R.id.settings_reveal_unplayed)).isChecked());
            ((CheckBox) settings.findViewById(R.id.settings_four)).setChecked(false);
            ((Spinner) settings.findViewById(R.id.settings_speed)).setSelection(2);
            click(settings, AlertDialog.BUTTON_POSITIVE);
            assertNull(checkpoint());
            assertTrue(prefs("competitive_rounds_v1").getAll().isEmpty());
        }
        TableActivity game = table(true);
        assertFalse(game.four);
        assertEquals(2, game.autoSpeed);
        assertFalse(game.revealUnplayed);
        assertEquals(1, game.dealNumber);
    }

    @Test public void existingGameAndPreferencesSurviveBothSettingsEntryPoints() throws Exception {
        TableActivity game = table(true);
        game.paused = true;
        game.saveSession();
        String committed = checkpoint();
        closeTable();
        try (ActivityController<HomeActivity> home = Robolectric.buildActivity(HomeActivity.class).setup()) {
            AlertDialog settings = openHomeSettings(home.get());
            ((Spinner) settings.findViewById(R.id.settings_surface)).setSelection(1);
            click(settings, AlertDialog.BUTTON_POSITIVE);
            assertEquals(committed, checkpoint());
        }
        game = table(true);
        assertTrue(game.paused && game.awaitingResume);
        assertEquals(TableSettings.FELTS[1], game.felt);
        game.settings();
        assertEquals(1, ((Spinner) game.settingsDialog.findViewById(R.id.settings_surface)).getSelectedItemPosition());
        ((CheckBox) game.settingsDialog.findViewById(R.id.settings_four)).setChecked(false);
        click(game.settingsDialog, AlertDialog.BUTTON_POSITIVE);
        assertEquals(committed, checkpoint());
        assertFalse(game.four);
        closeTable();
        try (ActivityController<HomeActivity> home = Robolectric.buildActivity(HomeActivity.class).setup()) {
            assertFalse(((CheckBox) openHomeSettings(home.get()).findViewById(R.id.settings_four)).isChecked());
        }
        assertEquals(committed, checkpoint());
    }

    @Test public void cancelLeavesSettingsAndAnOngoingGameUnchanged() throws Exception {
        prefs("table").edit().putInt("samples", 19).putBoolean("open", true).commit();
        TableActivity game = table(true);
        game.paused = true; game.saveSession();
        Map<String, ?> before = prefs("table").getAll();
        String current = checkpoint();
        try (ActivityController<HomeActivity> home = Robolectric.buildActivity(HomeActivity.class).setup()) {
            AlertDialog dialog = openHomeSettings(home.get());
            ((CheckBox) dialog.findViewById(R.id.settings_reveal_unplayed)).setChecked(true);
            click(dialog, AlertDialog.BUTTON_NEGATIVE);
        }
        game.settings();
        ((Spinner) game.settingsDialog.findViewById(R.id.settings_budget)).setSelection(2);
        click(game.settingsDialog, AlertDialog.BUTTON_NEGATIVE);
        assertEquals(before, prefs("table").getAll());
        assertEquals(current, checkpoint());
        assertEquals(19, game.samples);
    }

    @Test public void unwhistedDisclosureChangesOnlyOnTheFollowingDeal() throws Exception {
        TableActivity game = table(true);
        preparePhase(game, 1);
        String active = checkpoint();
        game.settings();
        ((CheckBox) game.settingsDialog.findViewById(R.id.settings_reveal_unplayed)).setChecked(true);
        ((CheckBox) game.settingsDialog.findViewById(R.id.settings_open_misere)).setChecked(false);
        click(game.settingsDialog, AlertDialog.BUTTON_POSITIVE);
        assertEquals(active, checkpoint());
        assertTrue(game.open);
        assertFalse(game.revealUnplayed);
        finishUnwhisted(game);
        assertFalse(game.completeShareAllowed());
        assertNull(game.review.distribution);
        String settlement = game.model.getJSONObject("settlement").toString();
        game.fresh(true);
        assertTrue(game.revealUnplayed);
        assertFalse(game.open);
        preparePhase(game, 1);
        assertFalse(game.completeShareAllowed());
        finishUnwhisted(game);
        assertEquals(settlement, game.model.getJSONObject("settlement").toString());
        assertNotNull(game.review.distribution);
        assertTrue(game.completeShareAllowed());
        assertEquals(2, game.rounds.length());
        game.settings();
        ((CheckBox) game.settingsDialog.findViewById(R.id.settings_reveal_unplayed)).setChecked(false);
        click(game.settingsDialog, AlertDialog.BUTTON_POSITIVE);
        assertTrue(game.completeShareAllowed());
        game.fresh(true);
        assertFalse(game.revealUnplayed);
        preparePhase(game, 1);
        finishUnwhisted(game);
        assertEquals(settlement, game.model.getJSONObject("settlement").toString());
        assertFalse(game.completeShareAllowed());
        assertEquals(3, prefs("competitive_rounds_v1").getAll().size());
    }

    @Test public void rotationKeepsTheSettingsDraftAndSpeedDoesNotChangeTheLegacyBudget() throws Exception {
        prefs("table").edit().putBoolean("ascending", true).putInt("samples", 19).putInt("auto_delay_ms", 777).commit();
        TableActivity game = table(true);
        game.paused = true; game.saveSession();
        String before = checkpoint();
        assertEquals(1, game.rankMode);
        game.settings();
        AlertDialog editor = game.settingsDialog;
        ((Spinner) editor.findViewById(R.id.settings_surface)).setSelection(2);
        Configuration landscape = new Configuration(game.getResources().getConfiguration());
        landscape.orientation = Configuration.ORIENTATION_LANDSCAPE;
        landscape.screenWidthDp = 750;
        game.onConfigurationChanged(landscape);
        assertSame(editor, game.settingsDialog);
        assertNotNull(editor.findViewById(R.id.settings_scroll));
        assertEquals(2, ((Spinner) editor.findViewById(R.id.settings_surface)).getSelectedItemPosition());
        ((Spinner) editor.findViewById(R.id.settings_speed)).setSelection(2);
        click(editor, AlertDialog.BUTTON_POSITIVE);
        assertEquals(before, checkpoint());
        assertEquals(777, game.autoStepDelay());
        assertEquals(19, game.samples);
        assertEquals(TableSettings.FELTS[2], game.felt);
        assertEquals(2, game.autoSpeed);
    }

    @Test public void portableDealAndSeparatelySavedVariationRoundTripExactly() throws Exception {
        TableActivity game = table(true);
        JSONObject fixture = finishRaspas(game);
        game.saveCompletedDeal();
        DealArchive archive = new DealArchive(game);
        DealArchive.Entry entry = archive.list().get(0);
        JSONObject legacy = new JSONObject(entry.data.toString());
        legacy.remove("portable");
        PortableDeal reconstructed = PortableDeal.original(new DealArchive.Entry(entry.id, legacy));
        assertEquals(fixture.getJSONArray("originalHands").toString(), reconstructed.fixture.getJSONArray("originalHands").toString());
        assertEquals(fixture.getJSONObject("settlement").toString(), reconstructed.fixture.getJSONObject("settlement").toString());
        assertFalse(reconstructed.fixture.has("seed"));
        assertFalse(reconstructed.fixture.has("snapshot"));
        PortableDeal exported = PortableDeal.original(entry);
        PortableDeal loaded = PortableDeal.decode(exported.encode());
        assertEquals(fixture.toString(), loaded.fixture.toString());
        assertEquals(fixture.toString(), PortableDeal.decode(fixture.toString().getBytes(StandardCharsets.UTF_8)).fixture.toString());
        JSONObject oldShare = new JSONObject(fixture.toString());
        oldShare.remove("competitive");
        oldShare.remove("revealUnplayed");
        assertEquals(oldShare.toString(), PortableDeal.decode(oldShare.toString().getBytes(StandardCharsets.UTF_8)).fixture.toString());
        int[] line = Arrays.copyOf(game.moves(), 8);
        String untouched = prefs(DealArchive.STORE).getString(entry.id, null);
        PortableDeal variation = PortableDeal.decode(PortableDeal.variation(entry, line).encode());
        String id = archive.importPortable(variation);
        assertNotEquals(entry.id, id);
        assertArrayEquals(line, archive.read(id).variation);
        assertEquals(untouched, prefs(DealArchive.STORE).getString(entry.id, null));
        assertEquals(fixture.toString(), PortableDeal.original(archive.read(id)).fixture.toString());
    }

    @Test public void malformedFilesAndCompetitiveCheckpointsCannotBeImported() throws Exception {
        TableActivity game = table(true);
        preparePhase(game, 1);
        String state = checkpoint();
        assertThrows(IllegalStateException.class, () -> game.shareIntent(TableActivity.SHARE_JSON));
        assertThrows(IllegalStateException.class, game::completedArchiveEntry);
        assertThrows(Exception.class, () -> PortableDeal.decode(state.getBytes(StandardCharsets.UTF_8)));
        String publicText = game.shareText();
        assertFalse(publicText.contains(Long.toString(game.seed)));
        assertFalse(publicText.contains(Long.toString(game.analysis)));
        assertFalse(publicText.contains("originalHands"));
        game.rewind();
        assertEquals(state, checkpoint());
        assertThrows(IOException.class, () -> PortableDeal.decode(new byte[PortableDeal.MAX_BYTES + 1]));
        assertThrows(IOException.class, () -> PortableDeal.decode(new byte[]{(byte) 0xc3, (byte) 0x28}));
        for (String invalid : new String[]{"{", "{schema:'preferans-lab.training.v1'}",
                "{\"schema\":\"preferans-lab.training.v1\",\"schema\":null}", "{} trailing",
                "{\"schema\":\"preferans-lab.training.v2\"}"})
            assertThrows(Exception.class, () -> PortableDeal.decode(invalid.getBytes(StandardCharsets.UTF_8)));
        assertTrue(new DealArchive(context()).list().isEmpty());
    }

    @Test public void archiveTrainingUsesTheGraphicTableAndCannotChangeThePool() throws Exception {
        TableActivity game = table(true);
        DealArchive archive = new DealArchive(game);
        JSONObject fixture = finishRaspas(game);
        JSONObject attemptedCheckpoint = new JSONObject(fixture.toString()).put("snapshot", game.snapshot());
        assertThrows(org.json.JSONException.class, () -> archive.importCompleted(attemptedCheckpoint));
        fixture.put("competitive", true).put("competitiveOrigin", true);
        String id = archive.importCompleted(fixture);
        String committed = checkpoint();
        Map<String, ?> stats = prefs("competitive_rounds_v1").getAll();
        Map<String, ?> practice = prefs("cardplay_stats_v1").getAll();
        String original = prefs(DealArchive.STORE).getString(id, null);
        closeTable();
        Intent archived = new Intent(context(), TableActivity.class).putExtra(TableActivity.ARCHIVE_ID, id)
                .putExtra("competitive", true);
        TableActivity training = table(archived);
        assertFalse(training.competitive);
        assertTrue(training.openTraining());
        assertEquals(View.GONE, training.tableHeader.play.getVisibility());
        assertEquals(View.VISIBLE, training.board.getVisibility());
        assertTrue(training.paused);
        press(training.tableRoot, "Вперёд на ход");
        assertEquals(1, training.path.size());
        assertEquals("Ход 1/30", training.status.getText());
        training.switchMode(true);
        assertNull(Shadows.shadowOf(training).getNextStartedActivity());
        press(training.tableRoot, "Назад на ход");
        assertTrue(training.path.isEmpty());
        assertTrue("Archive Auto must exercise the decision path", Long.bitCount(training.model.getLong("legal")) > 1);
        assertTrue(training.actionCache.get("auto_step").performClick());
        waitFor(() -> !training.auto && training.paused && training.path.size() == 1, training);
        assertEquals(fixture.getJSONArray("play").getJSONObject(0).getInt("card"), training.path.get(0).intValue());
        assertEquals(practice, prefs("cardplay_stats_v1").getAll());
        press(training.tableRoot, "Назад на ход");
        for (int move = 0; move < 30; move++) training.forward();
        assertTrue(training.done());
        assertEquals(30, training.path.size());
        assertTrue(training.actionCache.get("archive_save").performClick());
        assertEquals(2, archive.list().size());
        assertEquals(original, prefs(DealArchive.STORE).getString(id, null));
        assertEquals(committed, checkpoint());
        assertEquals(stats, prefs("competitive_rounds_v1").getAll());
        Bundle state = new Bundle();
        controller.saveInstanceState(state);
        closeTable();
        controller = Robolectric.buildActivity(TableActivity.class, archived).create(state).start().resume().visible();
        assertEquals(30, controller.get().path.size());
        assertTrue(controller.get().paused);
        assertEquals(committed, checkpoint());
    }

    @Test public void cancelPortablePickerLeavesTheArchiveAndJournalUntouched() {
        try (ActivityController<DealArchiveActivity> archive = Robolectric.buildActivity(DealArchiveActivity.class).setup()) {
            DealArchiveActivity activity = archive.get();
            press(activity.getWindow().getDecorView(), "Загрузить файл раздачи");
            Intent picker = Shadows.shadowOf(activity).getNextStartedActivityForResult().intent;
            assertEquals(Intent.ACTION_OPEN_DOCUMENT, picker.getAction());
            // Robolectric reports the launch through both activity queues.
            assertEquals(Intent.ACTION_OPEN_DOCUMENT, Shadows.shadowOf(activity).getNextStartedActivity().getAction());
            activity.onActivityResult(1, Activity.RESULT_CANCELED, new Intent().setData(Uri.parse("content://fixture/ignored")));
            tick(1);
            assertTrue(new DealArchive(context()).list().isEmpty());
            assertNull(checkpoint());
            assertNull(Shadows.shadowOf(activity).getNextStartedActivity());
        }
    }

    @Test public void cancelExportDirectoryDoesNotSaveOrAuthorizeAnything() throws Exception {
        TableActivity game = table(true);
        PortableDeal export = PortableDeal.completed(finishRaspas(game));
        String pool = checkpoint();
        Intent launch = new Intent(context(), DealArchiveActivity.class).putExtra(DealArchiveActivity.EXPORT_PAYLOAD, export.encode())
                .putExtra(DealArchiveActivity.EXPORT_TITLE, export.title);
        try (ActivityController<DealArchiveActivity> archive = Robolectric.buildActivity(DealArchiveActivity.class, launch).setup()) {
            DealArchiveActivity activity = archive.get();
            click(ShadowAlertDialog.getLatestAlertDialog(), AlertDialog.BUTTON_POSITIVE);
            assertEquals(Intent.ACTION_OPEN_DOCUMENT_TREE, Shadows.shadowOf(activity).getNextStartedActivityForResult().intent.getAction());
            activity.onActivityResult(2, Activity.RESULT_CANCELED, null);
            assertTrue(new DealArchive(context()).list().isEmpty());
            assertNull(new PortableStorage(context()).remembered());
            assertEquals(pool, checkpoint());
        }
    }

    @Test public void portableWriteDetectsCollisionsAndRecoversFromInterruption() throws Exception {
        MemoryTree directory = new MemoryTree();
        SharedPreferences journal = prefs("test-journal");
        byte[] wanted = "portable bytes".getBytes(StandardCharsets.UTF_8), old = {9};
        directory.files.put("Existing.json", old);
        assertThrows(PortableStorage.NameConflict.class,
                () -> PortableStorage.publish(directory, journal, "pending", "existing", wanted));
        assertArrayEquals(old, directory.files.get("Existing.json"));
        directory.interrupt = true;
        assertThrows(PowerLoss.class, () -> PortableStorage.publish(directory, journal, "pending", "saved", wanted));
        String temporary = journal.getString("pending", null);
        assertNotNull(temporary);
        assertFalse(directory.files.containsKey("saved.json"));
        assertArrayEquals(new byte[]{wanted[0]}, directory.files.get(temporary));
        directory.interrupt = false;
        PortableStorage.publish(directory, journal, "pending", "saved", wanted);
        assertFalse(directory.files.containsKey(temporary));
        assertArrayEquals(wanted, directory.files.get("saved.json"));
        assertArrayEquals(old, directory.files.get("Existing.json"));
        assertFalse(journal.contains("pending"));
        directory.failRename = true;
        assertThrows(IOException.class, () -> PortableStorage.publish(directory, journal, "pending", "denied", wanted));
        assertFalse(directory.files.containsKey("denied.json"));
        assertEquals(2, directory.files.size());
        directory.failRename = false;
        directory.revoke = true;
        assertThrows(SecurityException.class, () -> PortableStorage.publish(directory, journal, "pending", "denied", wanted));
        assertArrayEquals(wanted, directory.files.get("saved.json"));
        assertThrows(IOException.class, () -> PortableStorage.filename("../outside"));
    }

    @Test public void autoStepCommitsOneDecisionInEveryPhaseAndBothTables() throws Exception {
        prefs("table").edit().putBoolean(TableActivity.AUTO_ACK, true).putInt("samples", 8).commit();
        for (boolean competitive : new boolean[]{true, false}) {
            TableActivity t = table(competitive);
            for (int phase : new int[]{0, 1, 3, 4, 2}) {
                preparePhase(t, phase);
                int before = actions(t);
                assertEquals("Автошаг", t.actionCache.get("auto_step").getText());
                assertTrue(t.actionCache.get("auto_step").performClick());
                waitFor(() -> !t.auto && t.paused && actions(t) == before + 1, t);
                tick(20000);
                assertEquals("Extra move in phase " + phase, before + 1, actions(t));
                assertFalse(t.busy);
            }
            closeTable();
        }
    }

    @Test public void autoplayTimingDoesNotChangeTheDeterministicNativeLine() throws Exception {
        List<Integer> expected = new ArrayList<>();
        TableActivity control = table(true);
        preparePhase(control, 2);
        while (!control.done()) {
            int card = control.read(2).getInt("recommendation");
            expected.add(card);
            control.append(card);
        }
        String expectedSettlement = control.model.getJSONObject("settlement").toString();
        closeTable();
        for (int interval : new int[]{500, 10000}) {
            prefs(TableActivity.SESSION).edit().clear().commit();
            prefs("table").edit().putInt("samples", 8).putInt("auto_delay_ms", interval).commit();
            TableActivity game = table(true);
            preparePhase(game, 2);
            long seed = game.seed, analysis = game.analysis;
            game.setAuto(true);
            waitFor(game::done, game);
            assertEquals(expected, game.path);
            assertEquals(expectedSettlement, game.model.getJSONObject("settlement").toString());
            assertEquals(seed, game.seed);
            assertEquals(analysis, game.analysis);
            assertEquals(8, game.samples);
            closeTable();
        }
    }

    @Test public void stopCancelsQueuedOpponentWorkAcrossRotationAndNavigation() throws Exception {
        prefs("table").edit().putInt("samples", 8).commit();
        TableActivity game = table(true);
        preparePhase(game, 2);
        game.leader = 1; game.load();
        assertEquals(1, game.next());
        CountDownLatch blocked = new CountDownLatch(1), release = new CountDownLatch(1);
        game.worker.submit(() -> {
            blocked.countDown();
            try { release.await(10, TimeUnit.SECONDS); }
            catch (InterruptedException stopped) { Thread.currentThread().interrupt(); }
        });
        assertTrue(blocked.await(5, TimeUnit.SECONDS));
        try {
            game.setAuto(true);
            tick(game.autoStepDelay() + 10);
            assertTrue(game.busy);
            game.actionCache.get("auto").performClick();
            assertTrue(game.paused && !game.auto && !game.busy);
            String saved = checkpoint();
            Configuration landscape = new Configuration(game.getResources().getConfiguration());
            landscape.orientation = Configuration.ORIENTATION_LANDSCAPE;
            game.onConfigurationChanged(landscape);
            game.switchMode(false);
            assertNotNull(Shadows.shadowOf(game).getNextStartedActivity());
            release.countDown();
            game.worker.submit(() -> {}).get(5, TimeUnit.SECONDS);
            tick(20000);
            assertTrue(game.path.isEmpty());
            assertEquals(saved, checkpoint());
        } finally { release.countDown(); }
    }

    private static int actions(TableActivity table) {
        return table.auction.size() + table.defence.size() + table.path.size() + (table.discard == 0 ? 0 : 1)
                + (table.declared < 0 ? 0 : 1);
    }

    private static void preparePhase(TableActivity t, int phase) {
        t.paused = true; t.hold = false; t.awaitingResume = false;
        t.seed = 2026120603L + t.dealNumber - 1; t.analysis = 123; t.leader = phase == 4 ? 1 : 0;
        t.practiceAuction = !t.competitive;
        t.auction.clear(); t.defence.clear(); t.path.clear(); t.declared = -1; t.discard = t.selected = 0;
        if (phase == 2) t.auction.addAll(Arrays.asList(-1, -1, -1));
        else if (phase != 0) t.auction.addAll(Arrays.asList(0, -1, -1));
        if (phase == 4) t.defence.add(1);
        t.load();
        if (phase == 3) { chooseDiscard(t); t.load(); }
        assertEquals(phase, t.phase());
    }

    private static void chooseDiscard(TableActivity table) {
        long own = table.model.optLong("own"), one = Long.lowestOneBit(own);
        table.discard = one | Long.lowestOneBit(own & ~one);
    }

    private static void finishUnwhisted(TableActivity table) {
        chooseDiscard(table);
        table.declared = 0;
        table.defence.addAll(Arrays.asList(0, 0));
        table.load();
        assertTrue(table.done() && table.model.optBoolean("unplayed"));
    }

    private static JSONObject finishRaspas(TableActivity game) throws Exception {
        preparePhase(game, 2);
        while (!game.done()) game.append(game.read(2).getInt("recommendation"));
        assertEquals(30, game.path.size());
        assertTrue(game.finishedRecorded);
        return DealExport.fixture(game);
    }

    private static void waitFor(BooleanSupplier condition, TableActivity table) throws Exception {
        long deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(20);
        while (!condition.getAsBoolean() && System.nanoTime() < deadline) { tick(500); Thread.sleep(3); }
        assertTrue("phase=" + table.phase() + ", status=" + table.status.getText(), condition.getAsBoolean());
    }

    private static final class PowerLoss extends Error {}

    /** Test provider with deterministic interruption, permission and rename faults. */
    private static final class MemoryTree implements PortableStorage.DocumentTree {
        final Map<String, byte[]> files = new LinkedHashMap<>();
        boolean interrupt, failRename, revoke;

        private Uri uri(String name) { return Uri.parse("content://wp1").buildUpon().appendPath(name).build(); }
        @Override public Uri find(String name) {
            if (revoke) throw new SecurityException("write grant revoked");
            for (String existing : files.keySet()) if (existing.equalsIgnoreCase(name)) return uri(existing);
            return null;
        }
        @Override public Uri create(String name) { files.put(name, new byte[0]); return uri(name); }
        @Override public String name(Uri file) { return file.getLastPathSegment(); }
        @Override public void write(Uri file, byte[] payload) {
            files.put(name(file), Arrays.copyOf(payload, interrupt ? 1 : payload.length));
            if (interrupt) throw new PowerLoss();
        }
        @Override public byte[] read(Uri file) { return files.get(name(file)); }
        @Override public Uri rename(Uri file, String name) throws IOException {
            if (failRename || find(name) != null) throw new IOException("rename denied");
            files.put(name, files.remove(name(file)));
            return uri(name);
        }
        @Override public void delete(Uri file) { files.remove(name(file)); }
    }
}
