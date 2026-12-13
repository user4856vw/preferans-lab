package org.preferanslab;

import android.app.AlertDialog;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.ScrollView;
import java.io.File;
import java.io.FileOutputStream;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;
import org.robolectric.shadows.ShadowAlertDialog;
import static org.junit.Assert.*;

@RunWith(org.robolectric.RobolectricTestRunner.class)
@Config(sdk=35,manifest=Config.NONE)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class StageOneSettingsRendering {
    @Test public void sharedEditorLayoutAndScreenshotInBothOrientations() throws Exception {
        render("w360dp-h720dp-port-mdpi", 340, 640, "settings-portrait");
        render("w720dp-h360dp-land-mdpi", 580, 320, "settings-landscape");
    }

    private static void render(String config, int width, int height, String name) throws Exception {
        RuntimeEnvironment.setQualifiers(config);
        try (ActivityController<HomeActivity> home = Robolectric.buildActivity(HomeActivity.class).setup()) {
            Button entry = settingsButton(home.get().getWindow().getDecorView());
            assertNotNull(entry);
            assertTrue(entry.performClick());
            AlertDialog dialog = ShadowAlertDialog.getLatestAlertDialog();
            assertNotNull(dialog);
            View decor = dialog.getWindow().getDecorView();
            Shadows.shadowOf(Looper.getMainLooper()).idle();
            decor.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
            decor.layout(0, 0, width, height);
            ScrollView form = dialog.findViewById(R.id.settings_scroll);
            assertNotNull(form);
            assertTrue(form.getHeight() > 0);
            assertTrue(form.getChildAt(0).getHeight() > form.getHeight());
            assertTrue(dialog.getButton(AlertDialog.BUTTON_POSITIVE).getHeight() > 0);
            screenshot(decor, width, height, name);
            form.scrollTo(0, form.getChildAt(0).getHeight() - form.getHeight());
            assertTrue("Playback preferences must be reachable by scrolling", form.getScrollY() > 0);
            screenshot(decor, width, height, name + "-playback");
        }
    }

    private static void screenshot(View decor, int width, int height, String name) throws Exception {
        Bitmap view = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        try {
            decor.draw(new Canvas(view));
            assertNotEquals("Unrendered dialog", view.getPixel(width / 2, height / 2), view.getPixel(1, 1));
            String evidence = System.getenv("ATOMIC_EVIDENCE_DIR");
            if (evidence != null) {
                try (FileOutputStream stream = new FileOutputStream(new File(evidence, name + ".png"))) {
                    assertTrue(view.compress(Bitmap.CompressFormat.PNG, 100, stream));
                }
            }
        } finally { view.recycle(); }
    }

    private static Button settingsButton(View node) {
        if (node instanceof Button && "Настройки".contentEquals(((Button) node).getText())) return (Button) node;
        if (node instanceof ViewGroup) {
            for (int i = 0; i < ((ViewGroup) node).getChildCount(); i++) {
                Button match = settingsButton(((ViewGroup) node).getChildAt(i));
                if (match != null) return match;
            }
        }
        return null;
    }
}
