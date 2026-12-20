package org.preferanslab;

import android.app.Instrumentation;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Process;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry;
import androidx.test.runner.lifecycle.Stage;
import androidx.test.uiautomator.By;
import androidx.test.uiautomator.UiDevice;
import androidx.test.uiautomator.Until;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.UUID;

import static org.junit.Assert.*;

/** Supplementary device cases on a reserved disposable emulator with a genuine settled pool. */
@RunWith(AndroidJUnit4.class)
public final class StageFourDeviceTest {
    private final Instrumentation instrumentation = InstrumentationRegistry.getInstrumentation();
    private final Context target = instrumentation.getTargetContext();
    private final UiDevice device = UiDevice.getInstance(instrumentation);
    private final MigrationSessionTest ui = new MigrationSessionTest();

    private String argument(String key) {
        return InstrumentationRegistry.getArguments().getString(key, "");
    }

    private void disposable() throws Exception {
        assertEquals("wp11-disposable", argument("fixture"));
        assertEquals("1", device.executeShellCommand("getprop ro.kernel.qemu").trim());
    }

    private SharedPreferences prefs(String name) {
        return target.getSharedPreferences(name, Context.MODE_PRIVATE);
    }

    private SharedPreferences session() {
        return prefs(CompetitiveSessionStore.name(0));
    }

    private String active() {
        return session().getString(CompetitiveSessionStore.STATE, null);
    }

    private JSONObject committedGame() throws Exception {
        assertNotNull("A real persisted pool must already exist", active());
        return SessionSnapshot.read(active(), 0);
    }

    private File preferenceFile(String name) {
        return new File(target.getApplicationInfo().dataDir, "shared_prefs/" + name + ".xml");
    }

    private static String hash(File file) throws IOException {
        byte[] bytes = Files.readAllBytes(file.toPath());
        return PairedExperimentArchive.hash(new String(bytes, java.nio.charset.StandardCharsets.UTF_8));
    }

    private Map<String, ?> index() {
        return prefs(LabStats.ROUNDS).getAll();
    }

    private void counts(int current, int retired, int identified) throws Exception {
        JSONObject document = StatisticsSnapshot.read(target);
        assertEquals(current, document.getInt("unidentifiedCurrentLedgerRows"));
        assertEquals(retired, document.getLong("unidentifiedRetiredLedgerRows"));
        assertEquals(0, document.getInt("unreadableRetiredLedgers"));
        int settled = 0;
        JSONArray groups = document.getJSONArray("competitive");
        for (int i = 0; i < groups.length(); i++) settled += groups.getJSONObject(i).getInt("settled");
        assertEquals(identified, settled);
    }

    @Test public void adaptRealSettlementsForLegacyRetirementFault() throws Exception {
        disposable();
        // This is a separate fault fixture. The genuine in-place migration cases use
        // unmodified predecessor bytes. Only one settled row's representation changes here.
        JSONObject source = committedGame();
        JSONArray rows = source.getJSONArray("rounds");
        assertTrue(source.getBoolean("recorded"));
        assertEquals(2, rows.length());
        assertEquals(2, index().size());
        JSONObject original = rows.getJSONObject(0);
        String retiredIndexKey = StatisticsSnapshot.roundKey(original);
        assertTrue(index().containsKey(retiredIndexKey));
        JSONObject legacy = new JSONObject().put("number", original.getInt("number"))
            .put("contract", original.getString("contract")).put("settlement", original.getJSONObject("settlement"));
        rows.put(0, legacy);
        SessionSnapshot.read(source.toString(), 0);
        assertTrue(session().edit().putString(CompetitiveSessionStore.STATE, source.toString()).commit());
        assertTrue(prefs(LabStats.ROUNDS).edit().remove(retiredIndexKey).commit());
        counts(1, 0, 1);
        ui.emit(new JSONObject().put("publicBoundary", true).put("faultFixture", "legacy-row-projection")
            .put("legacyRowSha256", PairedExperimentArchive.hash(legacy.toString()))
            .put("active", 1).put("retired", 0).put("identified", 1));
    }

    private void confirmRetirement(String action) throws Exception {
        assertTrue(action.equals("close") || action.equals("reset"));
        ui.main(() -> {
            TableActivity table = MigrationSessionTest.table();
            if (action.equals("close")) table.confirmClosePool(); else table.confirmNewPool();
            return null;
        });
        ui.dialogButton("button1", action.equals("close") ? "Завершить текущую пулю" : "Новая пуля");
    }

    @Test public void terminateAtRetirementCommitBoundary() throws Exception {
        disposable();
        String action = argument("retirement_action");
        String stage = argument("retirement_stage");
        assertTrue(stage.equals("before") || stage.equals("after"));
        boolean before = stage.equals("before");
        ui.open();
        counts(1, 0, 1);
        JSONObject original = committedGame();
        String indexKey = StatisticsSnapshot.roundKey(original.getJSONArray("rounds").getJSONObject(1));
        String snapshotSha = PairedExperimentArchive.hash(active());
        SharedPreferences store = before ? prefs(LabStats.ROUNDS) : session();
        if (before) {
            assertTrue(store.contains(indexKey));
            assertTrue(store.edit().remove(indexKey).commit());
            assertFalse(store.contains(indexKey));
        }
        SharedPreferences.OnSharedPreferenceChangeListener listener = (properties, key) -> {
            if (!key.equals(before ? indexKey : CompetitiveSessionStore.LIFECYCLE)) return;
            try {
                assertTrue(MigrationSessionTest.table().done());
                counts(before ? 1 : 0, before ? 0 : 1, 1);
                if (before) assertEquals(snapshotSha, PairedExperimentArchive.hash(active()));
                else if (action.equals("close")) assertNull(active());
                else {
                    assertNotNull(active());
                    assertNotEquals(snapshotSha, PairedExperimentArchive.hash(active()));
                }
                File activeFile = preferenceFile(CompetitiveSessionStore.name(0));
                File indexFile = preferenceFile(LabStats.ROUNDS);
                assertFalse(new File(activeFile + ".bak").exists());
                assertFalse(new File(indexFile + ".bak").exists());
                ui.emit(new JSONObject().put("action", action).put("stage", stage).put("pid", Process.myPid())
                    .put("sourceSnapshotSha256", snapshotSha).put("sessionFileSha256", hash(activeFile))
                    .put("indexFileSha256", hash(indexFile)).put("committedBoundary", true));
                Process.killProcess(Process.myPid());
            } catch (Exception failure) {
                throw new AssertionError("Retirement boundary was not established", failure);
            }
        };
        store.registerOnSharedPreferenceChangeListener(listener);
        try {
            confirmRetirement(action);
        } finally {
            store.unregisterOnSharedPreferenceChangeListener(listener);
        }
        fail("The target survived the selected retirement commit boundary");
    }

    @Test public void recoverRetirementInFreshProcess() throws Exception {
        disposable();
        String action = argument("retirement_action");
        String stage = argument("retirement_stage");
        assertTrue(stage.equals("before") || stage.equals("after"));
        assertTrue(action.equals("close") || action.equals("reset"));
        boolean before = stage.equals("before");
        List<String> retained = new ArrayList<>();
        for (String key : session().getAll().keySet()) {
            if (key.startsWith(CompetitiveSessionStore.RETIRED_PREFIX)) retained.add(key);
        }
        assertEquals(before ? 0 : 1, retained.size());
        String receipt = before ? "" : session().getString(retained.get(0), "");
        String committed = active();
        if (!before && action.equals("close")) {
            assertNull(committed);
            assertEquals("closed", session().getString(CompetitiveSessionStore.LIFECYCLE, ""));
            // Opening the table is a new game after a valid close, so inspect the intact
            // retired authority first. Home is a normal launch with no game mutation.
            ui.home();
        } else {
            assertNotNull(committed);
            ui.open();
            assertEquals(committed, active());
            JSONObject state = committedGame();
            assertEquals(before ? 2 : 1, state.getInt("number"));
            assertEquals(before ? 2 : 0, state.getJSONArray("rounds").length());
        }
        counts(before ? 1 : 0, before ? 0 : 1, 1);
        if (!before) assertEquals(receipt, session().getString(retained.get(0), ""));
        ui.emit(new JSONObject().put("action", action).put("stage", stage).put("pid", Process.myPid())
            .put("activeSnapshotSha256", committed == null ? JSONObject.NULL : PairedExperimentArchive.hash(committed))
            .put("retainedSha256", receipt.isEmpty() ? JSONObject.NULL : PairedExperimentArchive.hash(receipt))
            .put("active", before ? 1 : 0).put("retired", before ? 0 : 1).put("identified", 1)
            .put("publicBoundary", true));
    }

    @Test public void rejectConflictingBatchOnDevice() throws Exception {
        disposable();
        JSONArray rows = committedGame().getJSONArray("rounds");
        JSONObject indexed = rows.getJSONObject(rows.length() - 1);
        String key = StatisticsSnapshot.roundKey(indexed);
        SharedPreferences records = prefs(LabStats.ROUNDS);
        assertEquals(indexed.toString(), records.getString(key, null));
        String baseline = hash(preferenceFile(LabStats.ROUNDS));
        Map<String, ?> original = records.getAll();
        JSONObject pending = new JSONObject(indexed.toString()).put("id", "7:1");
        JSONObject conflict = new JSONObject(pending.toString()).put("category",
                "auto".equals(pending.getString("category")) ? "manual" : "auto");
        JSONObject unrelated = new JSONObject(indexed.toString()).put("id", "7:2");
        assertFalse(original.containsKey(StatisticsSnapshot.roundKey(pending)));
        assertFalse(original.containsKey(StatisticsSnapshot.roundKey(unrelated)));
        for (JSONArray batch : new JSONArray[]{
                new JSONArray().put(pending).put(unrelated).put(conflict),
                new JSONArray().put(conflict).put(unrelated).put(pending)}) {
            assertFalse(LabStats.recordRounds(target, batch));
            assertEquals(original, records.getAll());
            assertEquals(baseline, hash(preferenceFile(LabStats.ROUNDS)));
        }
        assertTrue(LabStats.recordRounds(target, new JSONArray().put(indexed).put(indexed)));
        assertEquals(original, records.getAll());
        ui.emit(new JSONObject().put("publicBoundary", true).put("conflictOrdersRejected", 2)
            .put("indexSha256", baseline).put("identicalDuplicateIdempotent", true));
    }

    private String clipboardText() {
        ClipboardManager clipboard = (ClipboardManager) target.getSystemService(Context.CLIPBOARD_SERVICE);
        ClipData clip = clipboard.getPrimaryClip();
        if (clip == null || clip.getItemCount() == 0) return null;
        CharSequence value = clip.getItemAt(0).getText();
        return value == null ? null : value.toString();
    }

    private float copyStatistics(String action, String expected, float scale) throws Exception {
        float[] applied = new float[1];
        try {
            DeviceChecks.reveal(action, () -> {
                android.view.View button = DeviceChecks.statisticsAction(action, scale);
                if (button != null) applied[0] = button.getResources().getConfiguration().fontScale;
                return button;
            });
        } catch (AssertionError failure) {
            DiagnosticProbe.activities("statistics-copy");
            DiagnosticProbe.note("statistics-copy rotation=" + device.getDisplayRotation()
                    + " requestedScale=" + scale + " boundScale=" + applied[0]);
            throw failure;
        }
        assertEquals(scale, applied[0], .01f);
        // A no-op on the second locale must not inherit the first locale's JSON.
        // On this disposable emulator clearing also avoids placing a preview over Copy.
        String marker = "before-copy-" + UUID.randomUUID();
        boolean clear = android.os.Build.VERSION.SDK_INT >= 28;
        ui.main(() -> {
            ClipboardManager clipboard = (ClipboardManager) target.getSystemService(Context.CLIPBOARD_SERVICE);
            if (android.os.Build.VERSION.SDK_INT >= 28) clipboard.clearPrimaryClip();
            else clipboard.setPrimaryClip(ClipData.newPlainText("fixture", marker));
            return null;
        });
        assertEquals("Clipboard precondition failed", clear ? null : marker, ui.main(this::clipboardText));
        DeviceChecks.tappable(device, By.pkg(target.getPackageName()).text(action)).click();
        ui.await("Missing fresh export for " + action, 5000, () -> expected.equals(clipboardText()));
        return applied[0];
    }

    private void selectInterfaceLanguage(boolean english) throws Exception {
        String action = LabUi.english(target) ? "Interface language · English" : "Язык интерфейса · русский";
        String choice = english ? "English" : "Русский";
        instrumentation.startActivitySync(new Intent(target, WordsActivity.class)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
        device.setOrientationNatural();
        DeviceChecks.reveal(action, () -> {
            for (android.app.Activity a : ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED)) {
                if (a instanceof WordsActivity && !a.isFinishing()
                        && a.getResources().getConfiguration().orientation == Configuration.ORIENTATION_PORTRAIT)
                    return DeviceChecks.button(a.getWindow().getDecorView(), action);
            }
            return null;
        });
        DeviceChecks.tappable(device, By.pkg(target.getPackageName()).text(action)).click();
        DiagnosticProbe.note("statistics-language awaiting picker " + choice);
        assertTrue("Language dialog did not open", device.wait(Until.hasObject(
                By.pkg(target.getPackageName()).text("Язык / Language")), 10000));
        // A single-choice row is handled by its parent ListView. Tap exactly once.
        androidx.test.uiautomator.UiObject2[] row = new androidx.test.uiautomator.UiObject2[1];
        DeviceChecks.await("Language option not visible: " + choice, () -> {
            row[0] = device.findObject(By.pkg(target.getPackageName()).text(choice));
            return DeviceChecks.visible(row[0]) && row[0].isEnabled();
        });
        row[0].click();
        ui.await("Language change did not finish: " + choice, 12000, () ->
                LabUi.english(target) == english && ActivityLifecycleMonitorRegistry.getInstance()
                    .getActivitiesInStage(Stage.RESUMED).stream().noneMatch(a -> a instanceof WordsActivity));
        assertEquals(english, LabUi.english(target));
        DiagnosticProbe.note("statistics-language selected " + choice);
    }

    @Test public void localizedStatisticsRemainReachableAfterRotation() throws Exception {
        disposable();
        assertTrue("Start with a genuine settled pool", committedGame().getBoolean("recorded"));
        Map<String, ?> game = session().getAll(), stats = index(), training = prefs(LabStats.TRAINING).getAll();
        boolean originalLanguage = LabUi.english(target);
        float requestedScale = Float.parseFloat(argument("font_scale"));
        assertTrue("Use the configured large-font fixture", requestedScale >= 1.6f);
        String expected = StatisticsSnapshot.read(target).toString();
        JSONArray locales = new JSONArray();
        float observedScale = 0;
        try {
            for (boolean english : new boolean[]{false, true}) {
                selectInterfaceLanguage(english);
                instrumentation.startActivitySync(
                    new Intent(target, StatisticsActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK));
                String heading = english ? "Competitive table" : "Игровой стол";
                for (int orientation : new int[]{Configuration.ORIENTATION_PORTRAIT, Configuration.ORIENTATION_LANDSCAPE}) {
                    if (orientation == Configuration.ORIENTATION_LANDSCAPE) device.setOrientationLeft();
                    ui.await("Statistics orientation or font scale did not apply: " + orientation, 15000, () ->
                        ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED).stream()
                            .anyMatch(a -> a instanceof StatisticsActivity && !a.isFinishing()
                                && a.hasWindowFocus() && a.getResources().getConfiguration().orientation == orientation
                                && Math.abs(requestedScale - a.getResources().getConfiguration().fontScale) <= .01f));
                    assertTrue(device.wait(Until.hasObject(By.pkg(target.getPackageName()).text(heading)), 10000));
                }
                float measured = copyStatistics(english ? "Copy statistics JSON" : "Копировать JSON статистики",
                                                expected, requestedScale);
                if (english) assertEquals(observedScale, measured, .001f);
                observedScale = measured;
                locales.put(english ? "en" : "ru");
                // Dismiss the system clipboard preview before exposing the next dialog.
                if (android.os.Build.VERSION.SDK_INT >= 28) ui.main(() -> {
                    ((ClipboardManager) target.getSystemService(Context.CLIPBOARD_SERVICE)).clearPrimaryClip();
                    return null;
                });
            }
        } finally {
            LabUi.selectLanguage(target, originalLanguage);
            device.setOrientationNatural();
            device.unfreezeRotation();
        }
        assertEquals(game, session().getAll());
        assertEquals(stats, index());
        assertEquals(training, prefs(LabStats.TRAINING).getAll());
        ui.emit(new JSONObject().put("publicBoundary", true).put("fontScale", observedScale)
            .put("locales", locales)
            .put("statisticsJsonSha256", PairedExperimentArchive.hash(expected)));
    }

    @Test public void recoverPublishedResearchDealAndBlockIncompatibleContinuation() throws Exception {
        disposable();
        Map<String, ?> game = session().getAll(), stats = index(), training = prefs(LabStats.TRAINING).getAll();
        File root = new File(target.getCacheDir(), "wp11-probe-" + UUID.randomUUID());
        AutomaticExperimentArchive archive = new AutomaticExperimentArchive(root, AutomaticExperimentArchive.MAX_BYTES);
        AutomaticExperiment.Config config = new AutomaticExperiment.Config(2, 3, 8, 4, true, 16, 128, PairedExperiment.VOTE);
        AutomaticExperimentArchive.Run run = archive.create(config);
        AutomaticExperimentArchive.Progress running = archive.begin(run, run.progress, 0, 0, "wp11-device");
        AutomaticExperiment.Control control = new AutomaticExperiment.Control(() -> new DeviceResources.Snapshot());
        long start = android.os.SystemClock.elapsedRealtime();
        long cpuStart = android.os.Debug.threadCpuTimeNanos();
        JSONObject outcome = new JSONObject(AutomaticExperiment.executeDeal(config.count, 0, config.cards, config.budget,
                config.dealSeed, config.analysisSeed, config.trump, config.misere, config.policy, control, 20000L));
        long elapsed = Math.max(1, android.os.SystemClock.elapsedRealtime() - start);
        long cpu = (android.os.Debug.threadCpuTimeNanos() - cpuStart) / 1000000;
        // The archive uses millisecond resource bounds. The measured wall interval
        // brackets the CPU interval, with a possible one-millisecond clock rounding difference.
        assertTrue(cpu >= 0 && cpu <= elapsed + 1);
        long accountedWall = Math.max(elapsed, cpu);
        assertEquals("complete", outcome.getString("status"));
        // Publish the completed record while leaving the active checkpoint at its
        // earlier revision. This exercises the actual archive recovery boundary.
        archive.appendOutcome(run, running, outcome, true, accountedWall, cpu, accountedWall, cpu, "wp11-device");
        AutomaticExperimentArchive.Run recovered = archive.recover(run.id);
        assertEquals(1, recovered.progress.next);
        assertEquals(1, recovered.progress.complete);
        JSONObject report = ExperimentReports.automatic(recovered);
        assertEquals(report.toString(), ExperimentReports.automatic(archive.recover(run.id)).toString());
        String csv = ExperimentReports.automaticCsv(report);
        String[] csvFields = csv.split("\n")[1].split(",", -1);
        assertEquals(report.getInt("requested"), Integer.parseInt(csvFields[12]));
        assertEquals(recovered.progress.complete, Integer.parseInt(csvFields[14]));
        assertEquals(recovered.progress.evaluated, Long.parseLong(csvFields[19]));
        AutomaticExperimentArchive incompatible = new AutomaticExperimentArchive(root, AutomaticExperimentArchive.MAX_BYTES,
                new ExperimentEngineIdentity("0000000000000000000000000000000000000000000000000000000000000000",
                        "wp11-incompatible-probe"));
        assertFalse(incompatible.recover(run.id).compatible);
        assertThrows(IOException.class, () -> incompatible.resume(run.id));
        assertEquals(report.toString(), ExperimentReports.automatic(archive.recover(run.id)).toString());
        assertEquals(game, session().getAll());
        assertEquals(stats, index());
        assertEquals(training, prefs(LabStats.TRAINING).getAll());
        ui.emit(new JSONObject().put("publicBoundary", true).put("completed", recovered.progress.complete)
            .put("next", recovered.progress.next).put("actualEvaluations", recovered.progress.evaluated)
            .put("decisionWallMs", elapsed).put("threadCpuMs", cpu)
            .put("jsonSha256", PairedExperimentArchive.hash(report.toString()))
            .put("csvSha256", PairedExperimentArchive.hash(csv)).put("incompatibleReadOnly", true));
    }
}
