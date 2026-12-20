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
                if (view == null || !view.isShown() || !view.hasWindowFocus()
                        || view.getRootView().isLayoutRequested()) return;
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
