package org.preferanslab;

import android.app.Activity;
import android.content.res.Configuration;
import android.graphics.Rect;
import android.os.SystemClock;
import android.view.Surface;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.ScrollView;
import androidx.test.platform.app.InstrumentationRegistry;
import androidx.test.runner.lifecycle.ActivityLifecycleMonitorRegistry;
import androidx.test.runner.lifecycle.Stage;
import androidx.test.uiautomator.BySelector;
import androidx.test.uiautomator.StaleObjectException;
import androidx.test.uiautomator.UiDevice;
import androidx.test.uiautomator.UiObject2;

import java.util.function.BooleanSupplier;
import java.util.function.Supplier;

import static org.junit.Assert.*;

/** Poll observations only. Callers perform a single user action after the control is ready. */
final class DeviceChecks {
    private DeviceChecks() {}

    static void await(String message, BooleanSupplier observed) {
        long end = SystemClock.elapsedRealtime() + 15000;
        do {
            try {
                if (observed.getAsBoolean()) return;
            } catch (StaleObjectException replaced) {
                // A window or control changed while it was being inspected.
            }
            SystemClock.sleep(75);
        } while (SystemClock.elapsedRealtime() < end);
        fail(message);
    }

    static boolean onMain(BooleanSupplier condition) {
        boolean[] result = new boolean[1];
        InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> result[0] = condition.getAsBoolean());
        return result[0];
    }

    static boolean readyWindow(View view) {
        return view != null && view.isAttachedToWindow() && view.hasWindowFocus()
                && view.isShown() && !view.getRootView().isLayoutRequested()
                && view.getWidth() > 0 && view.getHeight() > 0;
    }

    static boolean homeWindowReady() {
        return onMain(() -> {
            for (Activity a : ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED))
                if (a instanceof HomeActivity && !a.isFinishing()
                        && readyWindow(a.getWindow().getDecorView())) return true;
            return false;
        });
    }

    // Only poll readiness; inject precisely one physical touch. Do not retry
    // an action that might have reached the application.
    static void tapFocused(UiDevice device, String description, Supplier<View> control) {
        tapStableTarget(device, description, control, true);
    }

    private static void tapStableTarget(UiDevice device, String description, Supplier<View> control, boolean clickable) {
        int[] point = new int[2];
        View[] previous = new View[1];
        Rect previousBounds = new Rect();
        try {
            await("No focused fully visible control: " + description, () -> onMain(() -> {
                View view = control.get();
                Rect visible = new Rect();
                if (!readyWindow(view) || !view.isEnabled() || (clickable && !view.isClickable())
                        || view.isLayoutRequested() || !view.getGlobalVisibleRect(visible)
                        || visible.width() != view.getWidth() || visible.height() != view.getHeight()) {
                    previous[0] = null;
                    return false;
                }
                // Observe the same actual view and bounds twice across main-loop
                // turns. A just-created or moving dialog is not a ready target.
                view.getLocationOnScreen(point);
                Rect screen = new Rect(point[0], point[1], point[0] + visible.width(), point[1] + visible.height());
                boolean stable = previous[0] == view && previousBounds.equals(screen);
                previous[0] = view;
                previousBounds.set(screen);
                if (!stable) return false;
                point[0] += view.getWidth() / 2;
                point[1] += view.getHeight() / 2;
                return true;
            }));
            DiagnosticProbe.note("focused control ready: " + description
                    + " screenBounds=" + previousBounds + " touch=" + point[0] + "," + point[1]);
            assertTrue("Control touch injection failed: " + description, device.click(point[0], point[1]));
            DiagnosticProbe.note("focused control tapped once: " + description);
        } catch (AssertionError | RuntimeException failure) {
            DiagnosticProbe.activities("focused-control-failed");
            DiagnosticProbe.snapshot(device, "focused-control-failed");
            throw failure;
        }
    }

    private static boolean containsText(View view, String text) {
        return exactTextView(view, text) != null;
    }

    // Includes non-visible descendants so a missing control can be
    // distinguished from a control clipped by the dialog's scroll viewport.
    static View exactTextView(View view, String text) {
        if (view instanceof android.widget.TextView
                && text.contentEquals(((android.widget.TextView)view).getText())) return view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); i++) {
                View found = exactTextView(group.getChildAt(i), text);
                if (found != null) return found;
            }
        }
        return null;
    }

    private static View choiceRow(View root, String text, int position) {
        if (root instanceof android.widget.ListView) {
            android.widget.ListView list = (android.widget.ListView)root;
            android.widget.ListAdapter adapter = list.getAdapter();
            if (!readyWindow(list) || !list.isEnabled() || list.isLayoutRequested()
                    || list.getOnItemClickListener() == null || adapter == null
                    || position < 0 || position >= adapter.getCount()
                    || !adapter.isEnabled(position)
                    || !text.equals(String.valueOf(adapter.getItem(position)))) return null;
            int child = position - list.getFirstVisiblePosition();
            if (child < 0 || child >= list.getChildCount()) return null;
            View row = list.getChildAt(child);
            return row != null && row.isEnabled() && containsText(row, text) ? row : null;
        }
        if (root instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)root;
            for (int i = 0; i < group.getChildCount(); i++) {
                View found = choiceRow(group.getChildAt(i), text, position);
                if (found != null) return found;
            }
        }
        return null;
    }

    static View focusedChoiceRow(String title, String text, int position) {
        View selected = null;
        for (View root : android.view.inspector.WindowInspector.getGlobalWindowViews()) {
            if (!readyWindow(root) || !containsText(root, title)) continue;
            View row = choiceRow(root, text, position);
            if (row == null) continue;
            assertNull("Multiple focused list rows: " + title + " / " + text, selected);
            selected = row;
        }
        return selected;
    }

    static void tapChoice(UiDevice device, String title, String text, int position) {
        // AlertDialog and Spinner.MODE_DIALOG rows are handled by the
        // ListView's item listener, not by View.isClickable on the child.
        // Match the exact focused dialog, adapter index, and rendered label.
        tapStableTarget(device, "choice " + title + " / " + text,
                () -> focusedChoiceRow(title, text, position), false);
    }

    static View focusedControl(int id) {
        View selected = null;
        for (View root : android.view.inspector.WindowInspector.getGlobalWindowViews()) {
            if (!readyWindow(root)) continue;
            View view = root.findViewById(id);
            if (view == null || !view.isShown()) continue;
            assertNull("Multiple focused controls: " + id, selected);
            selected = view;
        }
        return selected;
    }

    static View describedAction(View root, String description) {
        if (description.contentEquals(root.getContentDescription() == null ? "" : root.getContentDescription())
                && root.isClickable() && root.isShown()) return root;
        if (root instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) root;
            for (int i = 0; i < group.getChildCount(); i++) {
                View found = describedAction(group.getChildAt(i), description);
                if (found != null) return found;
            }
        }
        return null;
    }

    static View textAction(View root, String text) {
        if (root instanceof android.widget.TextView && root.isClickable() && root.isShown()
                && text.contentEquals(((android.widget.TextView)root).getText())) return root;
        if (root instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) root;
            for (int i = 0; i < group.getChildCount(); i++) {
                View found = textAction(group.getChildAt(i), text);
                if (found != null) return found;
            }
        }
        return null;
    }

    static View focusedTextAction(String text) {
        for (View root : android.view.inspector.WindowInspector.getGlobalWindowViews()) {
            if (!readyWindow(root)) continue;
            View found = textAction(root, text);
            if (found != null) return found;
        }
        return null;
    }

    static View tableAction(String description) {
        TableActivity table = activeTable();
        return table == null ? null : describedAction(table.getWindow().getDecorView(), description);
    }

    static boolean visible(UiObject2 node) {
        return node != null && !node.getVisibleBounds().isEmpty();
    }

    static UiObject2 tappable(UiDevice device, BySelector selector) {
        UiObject2[] ready = new UiObject2[1];
        await("No visible, enabled action: " + selector, () -> {
            UiObject2 node = device.findObject(selector);
            if (!visible(node) || !node.isEnabled() || !node.isClickable()) return false;
            ready[0] = node;
            return true;
        });
        return ready[0];
    }

    // Only the active screen's own scroll view can move. A visible button needs no scroll node.
    static void reveal(String label, Supplier<View> control) {
        View[] requested = new View[1];
        boolean[] ready = new boolean[1];
        await("Action did not become fully visible: " + label, () -> {
            InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> {
                ready[0] = false;
                View view = control.get();
                if (!readyWindow(view)) return;
                int width = view.getWidth(), height = view.getHeight();
                if (width <= 0 || height <= 0) return;
                Rect visible = new Rect();
                ready[0] = view.getGlobalVisibleRect(visible)
                        && visible.width() == width && visible.height() == height;
                if (!ready[0] && requested[0] != view) {
                    requested[0] = view;
                    view.requestRectangleOnScreen(new Rect(0, 0, width, height), true);
                }
            });
            return ready[0];
        });
    }

    static Button button(View root, String label) {
        if (root instanceof Button && label.contentEquals(((Button) root).getText())) return (Button) root;
        if (root instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) root;
            for (int i = 0; i < group.getChildCount(); i++) {
                Button result = button(group.getChildAt(i), label);
                if (result != null) return result;
            }
        }
        return null;
    }

    static Button homeButton(String label) {
        for (Activity a : ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED))
            if (a instanceof HomeActivity && !a.isFinishing()) return button(a.getWindow().getDecorView(), label);
        return null;
    }

    static View statisticsAction(String label, float scale) {
        for (Activity a : ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED)) {
            if (!(a instanceof StatisticsActivity) || a.isFinishing()) continue;
            Configuration config = a.getResources().getConfiguration();
            View window = a.getWindow().getDecorView();
            if (config.orientation != Configuration.ORIENTATION_LANDSCAPE
                    || Math.abs(config.fontScale - scale) > .01f || window.getWidth() <= window.getHeight()) continue;
            View tagged = window.findViewWithTag("statistics-scroll");
            if (!(tagged instanceof ScrollView) || !window.hasWindowFocus() || window.isLayoutRequested()) continue;
            ScrollView scroll = (ScrollView) tagged;
            Button action = button(scroll, label);
            if (action == null || !action.isShown() || action.getHeight() == 0
                    || scroll.getChildCount() != 1 || scroll.isLayoutRequested()) continue;
            // Copy is the final action. Rotation posts an asynchronous scroll restoration.
            // Move only this screen's viewport to its real end, then remeasure on the next poll.
            int end = Math.max(0, scroll.getChildAt(0).getHeight() + scroll.getPaddingTop()
                    + scroll.getPaddingBottom() - scroll.getHeight());
            if (scroll.getScrollY() < end) {
                scroll.scrollTo(0, end);
                return null;
            }
            return action;
        }
        return null;
    }

    private static TableActivity activeTable() {
        for (Activity a : ActivityLifecycleMonitorRegistry.getInstance().getActivitiesInStage(Stage.RESUMED))
            if (a instanceof TableActivity && !a.isFinishing()) return (TableActivity) a;
        return null;
    }

    // Measure the actual focused dialog button. Accessibility lookup alone can
    // succeed while a dialog is still acquiring focus or while its input is blocked.
    static Button focusedDialogButton(int id, String label) {
        Button selected = null;
        for (View root : android.view.inspector.WindowInspector.getGlobalWindowViews()) {
            if (!root.isAttachedToWindow() || !root.hasWindowFocus() || root.isLayoutRequested()) continue;
            View raw = root.findViewById(id);
            if (!(raw instanceof Button)) continue;
            Button button = (Button) raw;
            if (!label.equalsIgnoreCase(button.getText().toString()) || !button.isShown()
                    || !button.isEnabled() || !button.isClickable()) continue;
            assertNull("Multiple focused dialog buttons: " + label, selected);
            selected = button;
        }
        return selected;
    }

    private static Button autoConsentButton() {
        return focusedDialogButton(android.R.id.button1, "Авто");
    }

    static void confirmAutoConsent(UiDevice device) {
        TableActivity[] identity = new TableActivity[1];
        int[] epoch = new int[1];
        int[] point = new int[2];
        try {
            await("Auto consent dialog did not become ready", () -> {
                boolean[] ready = new boolean[1];
                InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> {
                    TableActivity table = activeTable();
                    Button button = autoConsentButton();
                    if (table == null || !table.foreground || !table.sessionReady || table.auto
                            || button == null || table.isFinishing()) return;
                    Rect bounds = new Rect();
                    if (button.getWidth() <= 0 || button.getHeight() <= 0
                            || !button.getGlobalVisibleRect(bounds) || bounds.width() != button.getWidth()
                            || bounds.height() != button.getHeight()) return;
                    identity[0] = table;
                    epoch[0] = table.epoch;
                    button.getLocationOnScreen(point);
                    point[0] += button.getWidth() / 2;
                    point[1] += button.getHeight() / 2;
                    ready[0] = true;
                });
                return ready[0];
            });
            DiagnosticProbe.note("auto-consent focused ready epoch=" + epoch[0]);
            assertTrue("Auto consent touch injection failed", device.click(point[0], point[1]));
            // No second tap. Require a real state transition, including when a
            // restored game already has usedAuto=true and is paused.
            await("Auto consent did not start automatic play", () -> {
                boolean[] ready = new boolean[1];
                InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> {
                    TableActivity t = activeTable();
                    ready[0] = t == identity[0] && t.foreground && t.usedAuto
                            && t.epoch != epoch[0] && autoConsentButton() == null
                            && (t.auto || (t.done() && t.finishedRecorded));
                });
                return ready[0];
            });
            DiagnosticProbe.note("auto-consent committed");
        } catch (AssertionError | RuntimeException failure) {
            InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> {
                TableActivity t = activeTable();
                if (t != null) DiagnosticProbe.note("auto-consent failed foreground=" + t.foreground
                        + " epoch=" + t.epoch + " requestedEpoch=" + epoch[0] + " used=" + t.usedAuto
                        + " auto=" + t.auto + " paused=" + t.paused + " busy=" + t.busy
                        + " focusedDialog=" + (autoConsentButton() != null));
            });
            throw failure;
        }
    }

    static void orientation(UiDevice device, Activity table, boolean portrait) {
        int wanted = portrait ? Configuration.ORIENTATION_PORTRAIT : Configuration.ORIENTATION_LANDSCAPE;
        int rotation = portrait ? Surface.ROTATION_0 : Surface.ROTATION_90;
        boolean[] ready = new boolean[1];
        String[] last = {""};
        await("Table did not settle at display rotation " + rotation, () -> {
            int actual = device.getDisplayRotation();
            InstrumentationRegistry.getInstrumentation().runOnMainSync(() -> {
                View window = table.getWindow().getDecorView();
                int w = window.getWidth(), h = window.getHeight();
                boolean resumed = ActivityLifecycleMonitorRegistry.getInstance()
                        .getActivitiesInStage(Stage.RESUMED).contains(table);
                int config = table.getResources().getConfiguration().orientation;
                ready[0] = actual == rotation && resumed && config == wanted
                        && !window.isLayoutRequested() && w > 0 && h > 0 && (portrait ? h > w : w > h);
                String state = "rotation=" + actual + " requested=" + rotation + " config=" + config
                        + " resumed=" + resumed + " window=" + w + "x" + h + " layout=" + window.isLayoutRequested();
                if (!state.equals(last[0])) DiagnosticProbe.note("table " + state);
                last[0] = state;
            });
            return ready[0] && device.getDisplayRotation() == rotation;
        });
    }
}
