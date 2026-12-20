package org.preferanslab;

import static org.junit.Assert.*;

import android.app.Instrumentation;
import android.content.Context;
import android.content.Intent;
import android.os.SystemClock;
import android.graphics.Rect;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.TextView;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry;
import androidx.test.runner.lifecycle.Stage;
import androidx.test.uiautomator.By;
import androidx.test.uiautomator.BySelector;
import androidx.test.uiautomator.StaleObjectException;
import androidx.test.uiautomator.UiDevice;
import androidx.test.uiautomator.UiObject2;
import androidx.test.uiautomator.Until;
import java.io.FileOutputStream;
import java.lang.reflect.Field;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.concurrent.Callable;
import java.util.concurrent.FutureTask;
import java.util.function.Supplier;
import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;

/** Candidate instrumentation also runs on pinned predecessors. Fixture writes are limited to settings and a seed source. */
public final class MigrationSessionTest {
    private static final String OBSERVATION = "release-migration-observation.json";
    private static final long ANALYSIS_SEED = 173219747503L;
    private static final long FIRST_SEED = 90100012003L;
    private static final int[] EMPTY = new int[0];
    private final Instrumentation instrumentation = InstrumentationRegistry.getInstrumentation();
    private final UiDevice device = UiDevice.getInstance(instrumentation);
    private final Context target = instrumentation.getTargetContext();

    <T> T main(Callable<T> action) throws Exception {
        FutureTask<T> task = new FutureTask<>(action);
        instrumentation.runOnMainSync(task);
        return task.get();
    }

    private static TableActivity resumedTable() {
        for (android.app.Activity activity : ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED))
            if (activity instanceof TableActivity) return (TableActivity)activity;
        return null;
    }

    static TableActivity table() {
        TableActivity activity = resumedTable();
        assertNotNull("Table has not resumed", activity);
        return activity;
    }

    void await(String description, long milliseconds, Callable<Boolean> condition) throws Exception {
        long deadline = SystemClock.elapsedRealtime() + milliseconds;
        do {
            if (main(condition)) return;
            SystemClock.sleep(75);
        } while (SystemClock.elapsedRealtime() < deadline);
        fail(description);
    }

    void awaitTable(boolean competitive) throws Exception {
        await("Requested table did not resume. Foreground: " + device.getCurrentPackageName(), 15000, () -> {
            TableActivity t = resumedTable();
            return t != null && t.competitive == competitive && !t.isFinishing();
        });
    }

    void click(String label) {
        click(By.pkg(target.getPackageName()).text(label), label);
    }

    private void tapFocused(String description, Supplier<View> control) throws Exception {
        int[] point = new int[2];
        await("No focused fully visible migration control: " + description, 15000, () -> {
            View view = control.get();
            if (view == null || !view.isAttachedToWindow() || !view.hasWindowFocus()
                    || !view.isShown() || !view.isEnabled() || !view.isClickable()
                    || view.getRootView().isLayoutRequested()) return false;
            Rect visible = new Rect();
            int width = view.getWidth(), height = view.getHeight();
            if (width <= 0 || height <= 0 || !view.getGlobalVisibleRect(visible)
                    || visible.width() != width || visible.height() != height) return false;
            view.getLocationOnScreen(point);
            point[0] += width / 2;
            point[1] += height / 2;
            return true;
        });
        DiagnosticProbe.note("migration focused control ready: " + description);
        assertTrue("Migration control touch injection failed: " + description, device.click(point[0], point[1]));
        DiagnosticProbe.note("migration control tapped once: " + description);
    }

    void dialogButton(String id, String label) {
        click(By.res("android", id).pkg(target.getPackageName()), label);
    }

    private void tapPoolDialog(int id, String label) throws Exception {
        tapFocused("dialog " + id + " " + label, () -> DeviceChecks.focusedDialogButton(id, label));
    }

    private void click(BySelector selector, String label) {
        long deadline = SystemClock.elapsedRealtime() + 12000;
        String observed = "";
        do {
            UiObject2 object = device.wait(Until.findObject(selector), 450);
            if (object != null) {
                try {
                    observed = object.getText();
                    if (label.equalsIgnoreCase(observed) && object.isEnabled()) {
                        object.click();
                        instrumentation.waitForIdleSync();
                        return;
                    }
                } catch (StaleObjectException replaced) {
                    // Reacquire the control if its window replaced the accessibility node before the touch.
                }
            }
        } while (SystemClock.elapsedRealtime() < deadline);
        fail("Missing enabled public control " + label + ". Last candidate label: " + observed);
    }

    void home() throws Exception {
        Intent launch = target.getPackageManager().getLaunchIntentForPackage(target.getPackageName());
        assertNotNull("Home entry point", launch);
        launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TASK);
        device.wakeUp();
        device.executeShellCommand("wm dismiss-keyguard");
        boolean recovered = recoverLauncher();
        assertTrue("Unexpected launch activity", instrumentation.startActivitySync(launch) instanceof HomeActivity);
        instrumentation.waitForIdleSync();
        long deadline = SystemClock.elapsedRealtime() + 15000;
        while (SystemClock.elapsedRealtime() < deadline) {
            if (device.hasObject(By.pkg("android").text("Pixel Launcher isn't responding"))) {
                assertFalse("Repeated external launcher ANR during migration", recovered);
                recovered = recoverLauncher();
            }
            if (target.getPackageName().equals(device.getCurrentPackageName())
                    && device.hasObject(By.pkg(target.getPackageName()).text("Игровой стол"))
                    && device.hasObject(By.pkg(target.getPackageName()).text("Учебный стол"))) return;
            SystemClock.sleep(100);
        }
        fail("Migration could not focus the Home window. Foreground package: " + device.getCurrentPackageName());
    }

    private boolean recoverLauncher() {
        BySelector title = By.pkg("android").text("Pixel Launcher isn't responding");
        if (!device.hasObject(title)) return false;
        DiagnosticProbe.note("Observed external Pixel Launcher ANR before foreground check");
        UiObject2 close = device.findObject(By.pkg("android").text("Close app"));
        assertNotNull("External Pixel Launcher ANR has no close button", close);
        assertTrue(close.isEnabled());
        close.click();
        assertTrue("External Pixel Launcher ANR stayed visible", device.wait(Until.gone(title), 10000));
        return true;
    }

    void open() throws Exception {
        home();
        click("Игровой стол");
        click("Сочи");
        awaitTable(true);
    }

    private int scenario() {
        String name = InstrumentationRegistry.getArguments().getString("migration_case", "");
        assertTrue("Expected an explicit migration scenario", name.matches("MIG-(0[1-9]|10)"));
        return Integer.parseInt(name.substring(4));
    }

    private static JSONObject replay(long seed, int leader, ArrayList<Integer> bids, long discard, int declared,
                                     ArrayList<Integer> whists, int action) throws Exception {
        return new JSONObject(TableActivity.profileStateVersioned(seed, ANALYSIS_SEED, leader,
            bids.stream().mapToInt(Integer::intValue).toArray(), discard, declared,
            whists.stream().mapToInt(Integer::intValue).toArray(), EMPTY, 8, false, action, 0, 0, new int[3], true));
    }

    /** Read-only rules oracle selects a seed. All actual bids and moves still come from the UI or production bots. */
    private static long selectSeed(int number, int leader, int opening) throws Exception {
        if (number == 1) return FIRST_SEED;
        for (long seed = FIRST_SEED; seed < FIRST_SEED + 256; seed++) {
            ArrayList<Integer> bids = new ArrayList<>(), whists = new ArrayList<>();
            JSONObject state = replay(seed, leader, bids, 0, -1, whists, 2);
            for (int step = 0; state.getInt("phase") == 0 && step < 60; step++) {
                int bid = state.getInt("next") == 0 ? (bids.isEmpty() ? opening : -1) : state.getInt("recommendation");
                bids.add(bid);
                state = replay(seed, leader, bids, 0, -1, whists, 2);
            }
            if (number == 5) {
                if (state.optBoolean("raspas")) return seed;
                continue;
            }
            if (state.getInt("phase") != 1 || state.getInt("bid") != opening) continue;
            if (number == 2 || number == 4) return seed;
            long hand = state.getLong("own"), first = Long.lowestOneBit(hand);
            long discard = first | Long.lowestOneBit(hand & ~first);
            state = replay(seed, leader, bids, discard, opening, whists, 2);
            while (state.getInt("phase") == 4) {
                whists.add(state.getInt("recommendation"));
                state = replay(seed, leader, bids, discard, opening, whists, 2);
            }
            if (state.getInt("phase") == 2 && !state.optBoolean("done")) return seed;
        }
        throw new AssertionError("Bounded seed search found no playable fixture for scenario " + number);
    }

    private static final class FixtureRandom extends SecureRandom {
        private final long seed;
        private final int leader;
        private int reads;
        FixtureRandom(long seed, int leader) { this.seed = seed; this.leader = leader; }
        @Override public int nextInt(int bound) { return bound == 3 ? leader : super.nextInt(bound); }
        @Override public long nextLong() {
            if (reads++ == 0) return seed;
            if (reads == 2) return ANALYSIS_SEED;
            return super.nextLong();
        }
    }

    private UiObject2 scoreControl(boolean forTap) {
        String label = "Пуля · гора · висты";
        String pkg = target.getPackageName();
        // Predecessors can expose a text button. The current icon exposes a description.
        BySelector[] selectors = {By.pkg(pkg).desc(label), By.pkg(pkg).text(label)};
        long deadline = SystemClock.elapsedRealtime() + 12000;
        do {
            for (BySelector selector : selectors) {
                try {
                    UiObject2 node = device.findObject(selector);
                    if (node != null && !node.getVisibleBounds().isEmpty()
                            && (!forTap || (node.isEnabled() && node.isClickable()))) return node;
                } catch (StaleObjectException replaced) {
                    // Query the live toolbar again before any tap.
                }
            }
            SystemClock.sleep(75);
        } while (SystemClock.elapsedRealtime() < deadline);
        throw new AssertionError("Score toolbar control unavailable, tap=" + forTap);
    }

    private static View scoreAction(View root) {
        if (!root.isShown()) return null;
        String label = "Пуля · гора · висты";
        if (root.isClickable() && root.isEnabled()
                && (label.contentEquals(root.getContentDescription() == null ? "" : root.getContentDescription())
                || (root instanceof TextView && label.contentEquals(((TextView)root).getText())))) return root;
        if (root instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)root;
            for (int i = 0; i < group.getChildCount(); i++) {
                View found = scoreAction(group.getChildAt(i));
                if (found != null) return found;
            }
        }
        return null;
    }

    private static View focusedScoreAction() {
        TableActivity activity = resumedTable();
        if (activity == null || activity.isFinishing() || !activity.competitive
                || !activity.foreground || !activity.sessionReady) return null;
        View window = activity.getWindow().getDecorView();
        return window.hasWindowFocus() && !window.isLayoutRequested() ? scoreAction(window) : null;
    }

    private void seedViaNewPool(long seed, int leader) throws Exception {
        scoreControl(false);
        main(() -> {
            Field rng = TableActivity.class.getDeclaredField("rng");
            rng.setAccessible(true);
            rng.set(table(), new FixtureRandom(seed, leader));
            return null;
        });
        try {
            tapFocused("score ledger", MigrationSessionTest::focusedScoreAction);
            tapPoolDialog(android.R.id.button3, "Новая пуля");
            tapPoolDialog(android.R.id.button1, "Новая пуля");
            await("Production new-pool action did not use the fixture seed", 12000, () -> {
                TableActivity t = resumedTable();
                return t != null && t.sessionReady && t.seed == seed
                        && t.analysis == ANALYSIS_SEED && t.leader == leader;
            });
        } catch (AssertionError | Exception failure) {
            DiagnosticProbe.activities("migration new-pool failure");
            DiagnosticProbe.snapshot(device, "migration-failure");
            throw failure;
        }
    }

    private static Button action(View view, String label) {
        if (!view.isShown() || !view.isEnabled()) return null;
        if (view instanceof Button && label.contentEquals(((Button)view).getText())) return (Button)view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); i++) {
                Button found = action(group.getChildAt(i), label);
                if (found != null) return found;
            }
        }
        return null;
    }

    private static void press(TableActivity t, String label) {
        Button button = action(t.actions, label);
        assertNotNull("Expected current public action " + label, button);
        assertTrue("Public action listener " + label, button.performClick());
    }

    private static void playCard(TableActivity t, long allowed) {
        assertTrue("Current public card choice is nonempty", allowed != 0);
        int card = Long.numberOfTrailingZeros(allowed);
        for (int i = 0; i < t.hand.getChildCount(); i++) {
            View view = t.hand.getChildAt(i);
            if (view instanceof TableActivity.CardButton && ((TableActivity.CardButton)view).card == card) {
                int length = t.path.size();
                long selected = t.selected;
                assertTrue(view.isShown() && view.isEnabled());
                assertTrue(view.performClick());
                assertTrue("Legal control committed progress", t.path.size() > length || t.selected != selected);
                return;
            }
        }
        fail("No visible legal player card");
    }

    private void autoplay() {
        DeviceChecks.tappable(device, By.pkg(target.getPackageName()).text("Авто")).click();
        DeviceChecks.confirmAutoConsent(device);
    }

    private boolean targetPhase(TableActivity t, int number) {
        if (number == 1) return t.phase() == 0 && t.next() == 0 && !t.auction.isEmpty();
        if (number == 2) return t.selecting() && t.declarer() == 0 && Long.bitCount(t.selected) == 1
            && Long.bitCount(t.model.optLong("talon")) == 2;
        if (number == 6) return t.done() && !t.model.optBoolean("unplayed") && t.finishedRecorded;
        if (number == 7) return t.playing() && t.paused && !t.auto && t.usedAuto && !t.done() && t.path.size() >= 3;
        return t.playing() && !t.done() && t.next() == 0 && !t.hold && t.path.size() >= 3 &&
            (number == 4 ? t.mode == 5 : number == 5 ? t.raspas() : t.mode >= 0 && t.mode < 5 && !t.raspas());
    }

    @Test public void preparePosition() throws Exception {
        int requested = scenario(), phase = requested >= 8 ? 3 : requested;
        int leader = phase == 1 ? 1 : 0;
        int bid = phase == 4 ? 15 : phase == 5 ? -1 : 0;
        assertTrue(target.getSharedPreferences("table", 0).edit().putBoolean("open", false)
            .putBoolean("auto_forced", false).putInt("samples", 8).putInt("auto_speed", 1)
            .putInt("auto_advice_mode", 0).putInt("trickDelay", 250).commit());
        long seed = selectSeed(phase, leader, bid);
        open();
        seedViaNewPool(seed, leader);
        long deadline = SystemClock.elapsedRealtime() + 180000;
        boolean autoStarted = false, explicitStop = false;
        while (SystemClock.elapsedRealtime() < deadline) {
            if (main(() -> targetPhase(table(), phase))) {
                assertTrue("Paused fixture required the public Stop action", phase != 7 || explicitStop);
                observe(true);
                return;
            }
            if (phase == 7 && !autoStarted && main(() -> table().playing() && !table().busy && !table().done())) {
                autoplay();
                autoStarted = true;
            }
            if (autoStarted) {
                explicitStop |= main(() -> {
                    TableActivity t = table();
                    if (!t.auto || t.path.size() < 3 || t.done()) return false;
                    press(t, "Остановить авто");
                    return true;
                });
            } else {
                String choice = main(() -> drive(table(), bid));
                if (choice != null) selectLiveContract(choice, bid);
            }
            SystemClock.sleep(35);
        }
        fail("Actual application did not reach the requested fixture phase");
    }

    @Test public void prepare044UpgradeData() throws Exception {
        assertEquals("0.4.4", target.getPackageManager().getPackageInfo(target.getPackageName(), 0).versionName);
        assertEquals(6, scenario());
        prepareTrainingRecord();
        preparePosition();
    }

    @Test public void prepare045UpgradeData() throws Exception {
        assertEquals("0.4.5", target.getPackageManager().getPackageInfo(target.getPackageName(), 0).versionName);
        assertEquals(6, scenario());
        prepareTrainingRecord();
        preparePosition();
        main(() -> { press(table(), "Сохранить раздачу"); return null; });
        assertEquals(1, new DealArchive(target).list().size());
        observe(true);
    }

    private void prepareTrainingRecord() throws Exception {
        android.content.SharedPreferences stats = target.getSharedPreferences("cardplay_stats_v1", 0);
        long games = stats.getLong("practice_auction/auto/raspas/games", 0);
        home();
        click("Учебный стол");
        click("Закрытые карты · обычная тренировка");
        awaitTable(false);
        click("Пас / Распасовка");
        click("Авто");
        long deadline = SystemClock.elapsedRealtime() + 120000;
        while (stats.getLong("practice_auction/auto/raspas/games", 0) == games &&
                SystemClock.elapsedRealtime() < deadline) SystemClock.sleep(50);
        assertEquals(games + 1, stats.getLong("practice_auction/auto/raspas/games", 0));
        assertTrue(main(() -> !table().competitive && table().done() && table().path.size() == 30));
    }

    @Test public void verify045ArchiveAfterUpgrade() throws Exception {
        assertEquals("0.4.6", target.getPackageManager().getPackageInfo(target.getPackageName(), 0).versionName);
        assertEquals(6, scenario());
        java.util.Map<String, ?> pool = target.getSharedPreferences("competitive_session", 0).getAll();
        java.util.Map<String, ?> index = target.getSharedPreferences("competitive_rounds_v1", 0).getAll();
        java.util.Map<String, ?> archived = target.getSharedPreferences("completed_deal_archive_v1", 0).getAll();
        assertTrue(pool.containsKey("state"));
        assertEquals(1, index.size());
        assertEquals(1, archived.size());
        DealArchive.Entry original = new DealArchive(target).list().get(0);
        // Only capture predecessor-compatible Strings in lambdas. Capturing Entry
        // would create a synthetic method signature that JUnit must resolve on 0.4.4,
        // which has no DealArchive even when running an unrelated preparation test.
        String originalId = original.id;
        String originalTitle = original.title;
        home();
        click("Архив раздач");
        UiObject2 entry = device.wait(Until.findObject(By.clazz(Button.class).textStartsWith(originalTitle)), 12000);
        assertNotNull("The predecessor's completed entry must be selectable", entry);
        entry.click();
        click("Тренировка по раздаче");
        awaitTable(false);
        main(() -> {
            TableActivity replay = table();
            assertFalse(replay.competitive);
            assertEquals(originalId, replay.getIntent().getStringExtra(TableActivity.ARCHIVE_ID));
            assertNotNull("Verified original replay model", replay.model);
            return null;
        });
        assertEquals(pool, target.getSharedPreferences("competitive_session", 0).getAll());
        assertEquals(index, target.getSharedPreferences("competitive_rounds_v1", 0).getAll());
        assertEquals(archived, target.getSharedPreferences("completed_deal_archive_v1", 0).getAll());
        emit(new JSONObject().put("publicBoundary", true).put("predecessorArchiveReopened", true)
            .put("competitiveSnapshotUnchanged", true));
    }

    @Test public void verifyArchived044Deal() throws Exception {
        open();
        android.content.SharedPreferences pool = target.getSharedPreferences(TableActivity.SESSION, 0);
        String original = pool.getString("state", null);
        assertNotNull(original);
        assertTrue(main(() -> table().done() && table().finishedRecorded && table().path.size() == 30));
        java.util.Map<String, ?> stats = target.getSharedPreferences("competitive_rounds_v1", 0).getAll();
        assertEquals(1, stats.size());
        main(() -> { press(table(), "Сохранить раздачу"); return null; });
        home();
        click("Архив раздач");
        UiObject2 entry = device.wait(Until.findObject(By.clazz(Button.class).textStartsWith("Раздача 1")), 12000);
        assertNotNull("Saved deal is visible after navigation", entry);
        entry.click();
        click("Переименовать раздачу");
        UiObject2 rename = device.wait(Until.findObject(By.clazz(android.widget.EditText.class)), 12000);
        assertNotNull(rename);
        rename.setText("Upgrade replay");
        UiObject2 save = device.wait(Until.findObject(By.res("android", "button1")), 12000);
        assertNotNull(save);save.click();
        click("Тренировка по раздаче");
        assertNotNull(device.wait(Until.findObject(By.text("Тренировка · открытые карты")), 12000));
        UiObject2 forward = device.wait(Until.findObject(By.textStartsWith("Вперёд на ход")), 12000);
        assertNotNull(forward);forward.click();
        assertNotNull(device.wait(Until.findObject(By.text("Ход 1/30")), 12000));
        click("Назад на ход");
        assertNotNull(device.wait(Until.findObject(By.text("Ход 0/30")), 12000));
        device.pressBack();
        click("Удалить раздачу");
        UiObject2 cancel = device.wait(Until.findObject(By.res("android", "button2")), 12000);
        assertNotNull(cancel);cancel.click();
        assertEquals("Upgrade replay", new DealArchive(target).list().get(0).title);
        click("Удалить раздачу");
        UiObject2 delete = device.wait(Until.findObject(By.res("android", "button1")), 12000);
        assertNotNull(delete);delete.click();
        assertNotNull(device.wait(Until.findObject(By.text("Сохранённых раздач пока нет.")), 12000));
        assertTrue(new DealArchive(target).list().isEmpty());
        assertEquals(original, pool.getString("state", null));
        assertEquals(stats, target.getSharedPreferences("competitive_rounds_v1", 0).getAll());
        emit(new JSONObject().put("publicBoundary", true).put("archiveOperations", true)
                .put("competitiveSnapshotUnchanged", true));
    }

    // The installed predecessor can have different integer resource IDs. Resolve its
    // own dialog and measure the actual button, including the scrollable misere row.
    private Button contractButton(int gridId, String label) {
        TableActivity t = resumedTable();
        if (t == null || t.contractDialog == null || !t.contractDialog.isShowing()) return null;
        View grid = t.contractDialog.findViewById(gridId);
        return grid == null || !grid.hasWindowFocus() ? null : action(grid, label);
    }

    private void selectLiveContract(String label, int bid) throws Exception {
        int gridId = target.getResources().getIdentifier("contract_scroll", "id", target.getPackageName());
        assertTrue("Missing contract grid resource", gridId != 0);
        int phase = main(() -> table().phase());
        int index = main(() -> table().auction.size());
        assertTrue("Unexpected contract phase", phase == 0 || phase == 3);
        DiagnosticProbe.note("migration-contract phase=" + phase + " awaiting grid");
        DeviceChecks.reveal(label, () -> contractButton(gridId, label));
        int[] point = main(() -> {
            Button cell = contractButton(gridId, label);
            assertNotNull("Contract grid changed before tap", cell);
            android.graphics.Rect visible = new android.graphics.Rect();
            assertTrue("Contract cell not fully visible", cell.isClickable() && cell.getGlobalVisibleRect(visible)
                    && visible.width() == cell.getWidth() && visible.height() == cell.getHeight());
            int[] xy = new int[2];
            cell.getLocationOnScreen(xy);
            return new int[]{xy[0] + cell.getWidth() / 2, xy[1] + cell.getHeight() / 2};
        });
        assertTrue("Contract tap rejected", device.click(point[0], point[1]));
        await("Contract did not commit the requested choice", 12000, () -> {
            TableActivity t = resumedTable();
            if (t == null || (t.contractDialog != null && t.contractDialog.isShowing())) return false;
            return phase == 0 ? t.auction.size() > index && t.auction.get(index) == bid : t.declared == bid;
        });
        DiagnosticProbe.note("migration-contract phase=" + phase + " committed");
    }

    private static String drive(TableActivity t, int bid) {
        if (t.busy || t.hold || t.done() || t.next() != 0) return null;
        if (t.phase() == 0) {
            if (!t.auction.isEmpty() || bid == -1) press(t, "Пас");
            else { assertTrue(t.allowed(bid)); press(t, "Сделать заявку"); return t.bidName(bid); }
        } else if (t.selecting()) {
            if (Long.bitCount(t.selected) == 2) press(t, "Подтвердить снос");
            else playCard(t, t.model.optLong("own") & ~t.selected);
        } else if (t.phase() == 3) {
            assertTrue(t.allowed(bid));
            press(t, "Заказать контракт");
            return t.bidName(bid);
        } else if (t.phase() == 4) {
            press(t, "Вист");
        } else if (t.playing()) {
            playCard(t, t.model.optLong("legal"));
        }
        return null;
    }

    @Test public void observeRestoredPosition() throws Exception {
        open();
        scoreControl(false);
        String committed = target.getSharedPreferences(TableActivity.SESSION, 0).getString("state", null);
        assertNotNull(committed);
        observe(true);
        // Long enough for normal bot and forced-play delays to have fired.
        SystemClock.sleep(2300);
        assertTrue("Restore must not commit an unsolicited event", committed.equals(
            target.getSharedPreferences(TableActivity.SESSION, 0).getString("state", null)));
        observe(true);
    }

    // Observation only: do not call autoResourcePaused(), schedule(), render(), or a solver.
    private void diagnoseAuto(String label) {
        try {
            String state = main(() -> {
                TableActivity t = resumedTable();
                if (t == null) return "no resumed table";
                return "auto=" + t.auto + " usedAuto=" + t.usedAuto + " paused=" + t.paused
                    + " foreground=" + t.foreground + " awaitingResume=" + t.awaitingResume
                    + " busy=" + t.busy + " hold=" + t.hold + " sessionReady=" + t.sessionReady
                    + " finishedRecorded=" + t.finishedRecorded + " epoch=" + t.epoch
                    + " auctionCount=" + t.auction.size() + " defenceCount=" + t.defence.size()
                    + " playCount=" + t.path.size()
                    + (t.model == null ? " model=null" : " phase=" + t.phase() + " next=" + t.next()
                        + " done=" + t.done())
                    + " status=" + (t.status == null ? "(none)" : t.status.getText());
            });
            DiagnosticProbe.note(label + " " + state);
        } catch (Exception e) {
            DiagnosticProbe.note(label + " unavailable: " + e.getClass().getSimpleName());
        }
    }

    @Test public void continueAndSettle() throws Exception {
        try {
            open();
            int number = scenario();
            boolean wasComplete = main(() -> table().done());
            if (wasComplete) click("Следующая раздача");
            // MIG-07 specifically proves a new explicit action can reenable automatic play.
            // Retain the same two public actions and the same settlement deadline.
            diagnoseAuto("migration-before-auto");
            DeviceChecks.tappable(device, By.pkg(target.getPackageName()).text("Авто")).click();
            diagnoseAuto("migration-before-confirm");
            DeviceChecks.confirmAutoConsent(device);
            diagnoseAuto("migration-after-confirm");
            long deadline = SystemClock.elapsedRealtime() + 240000;
            long nextSample = 0;
            while (!main(() -> table().done() && table().finishedRecorded) && SystemClock.elapsedRealtime() < deadline) {
                if (SystemClock.elapsedRealtime() >= nextSample) {
                    diagnoseAuto("migration-progress");
                    nextSample = SystemClock.elapsedRealtime() + 2000;
                }
                SystemClock.sleep(50);
            }
            diagnoseAuto("migration-final");
            assertTrue("Intentional play must reach a genuine settled deal", main(() -> table().done()));
            assertTrue(number != 7 || main(() -> table().usedAuto));
            observe(false);
        } catch (AssertionError | Exception failure) {
            diagnoseAuto("migration-failure");
            DiagnosticProbe.snapshot(device, "migration-failure");
            throw failure;
        }
    }

    @Test public void observeMissingSessionLaunch() throws Exception {
        open();
        scoreControl(false);
        observe(false);
    }

    @Test public void rejectsDamagedPersistence() throws Exception {
        open();
        assertNotNull(device.wait(Until.findObject(By.text("Не удалось восстановить пулю")), 15000));
        main(() -> {
            TableActivity t = table();
            assertFalse(t.sessionReady);
            assertNull(t.model);
            assertFalse(t.completeShareAllowed());
            assertEquals("", t.shareText());
            return null;
        });
        emit(new JSONObject().put("corruptionRejected", true).put("publicBoundary", true));
    }

    private void observe(boolean requireQuiescent) throws Exception {
        JSONObject observation = main(() -> {
            TableActivity t = table();
            assertTrue(t.sessionReady && t.competitive);
            assertNotNull(t.model);
            if (requireQuiescent) assertFalse(t.auto);
            JSONObject snapshot = t.snapshot();
            // The producer reads actual production persistence, not a separately manufactured fixture.
            JSONObject disk = new JSONObject(target.getSharedPreferences(TableActivity.SESSION, 0).getString("state", ""));
            assertTrue("Live session differs from its production persistence", snapshot.toString().equals(disk.toString()));
            if (!t.done()) {
                JSONArray hands = t.model.optJSONArray("hands");
                assertTrue(hands == null || hands.isNull(1) && hands.isNull(2));
                assertFalse(t.completeShareAllowed());
                String share = t.shareText();
                assertEquals(share, t.shareText(true));
                assertFalse(share.contains("originalHands") || share.contains("preferans-lab-deal-v1")
                    || share.contains(Long.toString(t.seed)) || share.contains(Long.toString(t.analysis)));
                try { t.shareIntent(TableActivity.SHARE_JSON); fail("Unfinished deal was exportable"); }
                catch (IllegalStateException expected) { /* Production prevents full export. */ }
            }
            JSONArray tricks = t.model.optJSONArray("tricks");
            if (tricks == null) tricks = new JSONArray(new int[3]);
            JSONObject position = new JSONObject().put("phase", t.phase()).put("actor", t.next())
                .put("tricks", tricks).put("bid", t.model.optInt("bid", -1)).put("mode", t.mode)
                .put("raspas", t.raspas()).put("done", t.done()).put("unplayed", t.model.optBoolean("unplayed"));
            return new JSONObject().put("position", position).put("paused", t.paused)
                .put("samples", t.samples).put("autoUsed", t.usedAuto).put("publicBoundary", true);
        });
        emit(observation);
    }

    void emit(JSONObject value) throws Exception {
        try (FileOutputStream stream = target.openFileOutput(OBSERVATION, Context.MODE_PRIVATE)) {
            stream.write(value.toString().getBytes(StandardCharsets.UTF_8));
            stream.getFD().sync();
        }
    }
}
