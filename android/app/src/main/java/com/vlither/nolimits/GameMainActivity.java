package com.vlither.nolimits;

import android.Manifest;
import android.app.AlertDialog;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.text.method.PasswordTransformationMethod;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.util.Base64;
import android.util.Log;
import android.view.Display;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.Window;
import android.view.WindowManager;
import android.widget.EditText;

import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.view.WindowInsetsControllerCompat;

import com.google.androidgamesdk.GameActivity;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

import org.json.JSONArray;
import org.json.JSONObject;

// Android entry point for the GameActivity backend. The native side reaches
// these methods by name (JNI), so keep them public and unrenamed. All UI is
// drawn by ImGui from the native side.
public class GameMainActivity extends GameActivity {
    private static final int REQ_WRITE_STORAGE = 1001;
    private static final int REQ_IMPORT_SKINS = 1002;
    private static final int PHOTO_QUEUE_CAPACITY = 4;
    private final ExecutorService photoExecutor = new ThreadPoolExecutor(
            1, 1, 0L, TimeUnit.MILLISECONDS,
            new ArrayBlockingQueue<>(PHOTO_QUEUE_CAPACITY),
            new ThreadPoolExecutor.DiscardOldestPolicy());
    private int[] supportedRefreshRates;
    private AlertDialog activeTextDialog;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        applyImmersive();
    }

    protected void onDestroy() {
        if (activeTextDialog != null && activeTextDialog.isShowing()) {
            activeTextDialog.dismiss();
            activeTextDialog = null;
        }
        // Kill photo writes run on a dedicated executor: stop it with the
        // activity instead of leaking the thread until process death.
        photoExecutor.shutdown();
        super.onDestroy();
    }

    // Ask the framework to deliver touch events as soon as they happen
    // instead of batching the MOVE samples to the next VSync.
    @Override
    public boolean dispatchTouchEvent(MotionEvent ev) {
        if (ev.getActionMasked() == MotionEvent.ACTION_DOWN) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                getWindow().getDecorView().requestUnbufferedDispatch(
                        InputDevice.SOURCE_TOUCHSCREEN);
            } else {
                getWindow().getDecorView().requestUnbufferedDispatch(ev);
            }
        }
        return super.dispatchTouchEvent(ev);
    }

    // Edge-to-edge fullscreen: hide the status/navigation bars and draw into
    // the display cutout. Without this the app content is inset by the notch
    // and the system bars, which also shifted the touch coordinates.
    private void applyImmersive() {
        Window window = getWindow();
        WindowCompat.setDecorFitsSystemWindows(window, false);
        WindowInsetsControllerCompat controller =
                WindowCompat.getInsetsController(window, window.getDecorView());
        controller.hide(WindowInsetsCompat.Type.systemBars());
        controller.setSystemBarsBehavior(
                WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowManager.LayoutParams lp = window.getAttributes();
            lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
            window.setAttributes(lp);
        } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = window.getAttributes();
            lp.layoutInDisplayCutoutMode =
                    WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            window.setAttributes(lp);
        }
    }

    // The native side asks for these to pace frames and to hint the display.
    private Display currentDisplay() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
                ? getDisplay()
                : getWindowManager().getDefaultDisplay();
    }

    public float getDisplayRefreshRate() {
        Display display = currentDisplay();
        return display != null ? display.getRefreshRate() : 60.0f;
    }

    public float getDisplayMaxRefreshRate() {
        Display display = currentDisplay();
        if (display == null) return 60.0f;
        float max = 0.0f;
        for (Display.Mode mode : display.getSupportedModes()) {
            if (mode.getRefreshRate() > max) max = mode.getRefreshRate();
        }
        return max > 1.0f ? max : display.getRefreshRate();
    }

    public synchronized int[] getSupportedRefreshRates() {
        if (supportedRefreshRates != null) return supportedRefreshRates;
        Display display = currentDisplay();
        if (display == null) return new int[]{60};
        Display.Mode[] modes = display.getSupportedModes();
        int[] tmp = new int[modes.length];
        int n = 0;
        for (Display.Mode mode : modes) {
            int hz = Math.round(mode.getRefreshRate());
            if (hz < 30) continue;
            boolean seen = false;
            for (int i = 0; i < n; i++) {
                if (tmp[i] == hz) { seen = true; break; }
            }
            if (!seen) tmp[n++] = hz;
        }
        if (n == 0) return new int[]{60};
        int[] out = new int[n];
        System.arraycopy(tmp, 0, out, 0, n);
        java.util.Arrays.sort(out);
        supportedRefreshRates = out;
        return out;
    }

    // Requests the exact display mode for this refresh rate, keeping the
    // current physical resolution. The system may still override it.
    public void setPreferredDisplayRate(final float hz) {
        runOnUiThread(() -> {
            Display display = currentDisplay();
            if (display == null) return;
            if (Math.abs(display.getRefreshRate() - hz) < 0.5f) return;
            Display.Mode current = display.getMode();
            Display.Mode best = null;
            for (Display.Mode mode : display.getSupportedModes()) {
                if (mode.getPhysicalWidth() != current.getPhysicalWidth() ||
                        mode.getPhysicalHeight() != current.getPhysicalHeight())
                    continue;
                if (best == null ||
                        Math.abs(mode.getRefreshRate() - hz) <
                                Math.abs(best.getRefreshRate() - hz))
                    best = mode;
            }
            if (best == null) return;
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.preferredDisplayModeId = best.getModeId();
            getWindow().setAttributes(lp);
        });
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        // The bars come back after dialogs, the recents switch, etc.
        if (hasFocus) applyImmersive();
    }

    public void openTextDialog(final String title, final String value,
                               final int fieldId) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (activeTextDialog != null && activeTextDialog.isShowing()) {
                    activeTextDialog.dismiss();
                }
                final EditText input = new EditText(GameMainActivity.this);
                if (fieldId == 5) {
                    input.setInputType(InputType.TYPE_CLASS_TEXT);
                } else if (fieldId == 6) {
                    input.setTransformationMethod(
                            PasswordTransformationMethod.getInstance());
                }
                input.setText(value);
                input.setSelection(input.getText().length());
                activeTextDialog = new AlertDialog.Builder(GameMainActivity.this)
                        .setTitle(title)
                        .setView(input)
.setPositiveButton(fieldId == 7 ? "Send" : "OK", (dialog, which) ->
                        nativeTextSubmit(fieldId,
                                input.getText().toString().getBytes(
                                        StandardCharsets.UTF_8)))
                        .setNegativeButton("Cancel", null)
                        .show();
            }
        });
    }

    private static native void nativeTextSubmit(int fieldId, byte[] text);

    private static native void nativeSkinImport(byte[] data);

    public void openSkinImportPicker() {
        runOnUiThread(() -> {
            try {
                Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType("*/*");
                startActivityForResult(intent, REQ_IMPORT_SKINS);
            } catch (Exception ignored) {
            }
        });
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_IMPORT_SKINS && resultCode == RESULT_OK && data != null) {
            final Uri uri = data.getData();
            if (uri == null) return;
            photoExecutor.execute(() -> {
                InputStream in = null;
                try {
                    in = getContentResolver().openInputStream(uri);
                    if (in == null) return;
                    ByteArrayOutputStream out = new ByteArrayOutputStream();
                    byte[] buf = new byte[4096];
                    int n;
                    while ((n = in.read(buf)) != -1) {
                        if (out.size() + n > 2097152) return;
                        out.write(buf, 0, n);
                    }
                    nativeSkinImport(out.toByteArray());
                } catch (Exception ignored) {
                } finally {
                    if (in != null) {
                        try {
                            in.close();
                        } catch (IOException ignored) {
                        }
                    }
                }
            });
        }
    }

    public byte[] fetchUrlBytes(String urlStr) {
        HttpURLConnection conn = null;
        InputStream in = null;
        try {
            URL url = new URL(urlStr);
            conn = (HttpURLConnection) url.openConnection();
            conn.setRequestMethod("GET");
            conn.setConnectTimeout(4000);
            conn.setReadTimeout(4000);
            conn.setUseCaches(false);
            conn.setRequestProperty("User-Agent", "Mozilla/5.0");
            int code = conn.getResponseCode();
            if (code < 200 || code >= 300) return null;
            in = conn.getInputStream();
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            byte[] buf = new byte[4096];
            int n;
            while ((n = in.read(buf)) != -1) {
                if (out.size() + n > 1048576) return null;
                out.write(buf, 0, n);
            }
            return out.toByteArray();
        } catch (Exception e) {
            return null;
        } finally {
            if (in != null) {
                try {
                    in.close();
                } catch (IOException ignored) {
                }
            }
            if (conn != null) conn.disconnect();
        }
    }

    public void requestKillPhotosPermission() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (Build.VERSION.SDK_INT <= 28 &&
                        checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) !=
                                PackageManager.PERMISSION_GRANTED) {
                    requestPermissions(
                            new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE},
                            REQ_WRITE_STORAGE);
                }
            }
        });
    }

    private static int clamp255(int v) {
        return v < 0 ? 0 : (v > 255 ? 255 : v);
    }

    private static Bitmap watermark(byte[] png, byte[] nickname,
                                    float[] nameXY, float[] nameRGB,
                                    byte[] nameText, float[] assist,
                                    float assistThickness, float namePx) {
        BitmapFactory.Options options = new BitmapFactory.Options();
        options.inPreferredConfig = Bitmap.Config.ARGB_8888;
        options.inMutable = true;
        Bitmap bitmap = BitmapFactory.decodeByteArray(png, 0, png.length, options);
        if (bitmap == null) return null;
        Canvas canvas = new Canvas(bitmap);
        float w = bitmap.getWidth();
        float h = bitmap.getHeight();

        if (nameText != null && nameXY != null && nameRGB != null) {
            String[] names =
                    new String(nameText, StandardCharsets.UTF_8).split("\0", -1);
            Paint np = new Paint(Paint.ANTI_ALIAS_FLAG);
            np.setTextAlign(Paint.Align.CENTER);
            np.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.BOLD));
            np.setTextSize(Math.max(6f, namePx));
            np.setShadowLayer(3f, 0f, 1f, 0x90000000);
            for (int i = 0; i < names.length; i++) {
                int base = i * 2;
                int cbase = i * 3;
                if (base + 1 >= nameXY.length || cbase + 2 >= nameRGB.length)
                    break;
                if (names[i].isEmpty()) continue;
                np.setColor(Color.rgb(clamp255((int) (nameRGB[cbase] * 255)),
                        clamp255((int) (nameRGB[cbase + 1] * 255)),
                        clamp255((int) (nameRGB[cbase + 2] * 255))));
                canvas.drawText(names[i], nameXY[base], nameXY[base + 1], np);
            }
        }
        if (assist != null && assist.length >= 8 && assist[0] > 0.5f) {
            Paint lp = new Paint(Paint.ANTI_ALIAS_FLAG);
            lp.setStyle(Paint.Style.STROKE);
            lp.setStrokeWidth(Math.max(1f, assistThickness));
            lp.setColor(Color.rgb(clamp255((int) (assist[5] * 255)),
                    clamp255((int) (assist[6] * 255)),
                    clamp255((int) (assist[7] * 255))));
            canvas.drawLine(assist[1], assist[2], assist[3], assist[4], lp);
        }

        String nick = new String(nickname, StandardCharsets.UTF_8).trim();
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setColor(0xCCFFFFFF);
        paint.setTextSize(w * 0.055f);
        paint.setTypeface(Typeface.create(Typeface.MONOSPACE, Typeface.BOLD));
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setShadowLayer(4f, 0f, 2f, 0xB0000000);
        if (!nick.isEmpty()) canvas.drawText(nick, w / 2f, h - w * 0.05f, paint);

        return bitmap;
    }

    private static void writePhoto(OutputStream os, Bitmap marked,
                                   byte[] original, int format)
            throws IOException {
        if (marked == null) {
            os.write(original);
            return;
        }
        marked.compress(format == 1 ? Bitmap.CompressFormat.JPEG
                                    : Bitmap.CompressFormat.PNG,
                        format == 1 ? 95 : 100, os);
    }

    public void saveKillPhoto(final byte[] png, final int format,
                              final int killCount, final int rank,
                              final int total, final int score,
                              final byte[] nickname, final float[] nameXY,
                              final float[] nameRGB, final byte[] nameText,
                              final float[] assist,
                              final float assistThickness,
                              final float namePx) {
        photoExecutor.execute(new Runnable() {
            @Override
            public void run() {
                Bitmap marked = watermark(png, nickname, nameXY, nameRGB,
                        nameText, assist, assistThickness, namePx);
                String name = "kill_" +
                        new SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(new Date()) +
                        "_" + killCount + (format == 1 ? ".jpg" : ".png");
                try {
                    if (Build.VERSION.SDK_INT >= 29) {
                        ContentResolver resolver = getContentResolver();
                        ContentValues values = new ContentValues();
                        values.put(MediaStore.Images.Media.DISPLAY_NAME, name);
                        values.put(MediaStore.Images.Media.MIME_TYPE,
                                format == 1 ? "image/jpeg" : "image/png");
                        values.put(MediaStore.Images.Media.RELATIVE_PATH,
                                Environment.DIRECTORY_PICTURES + "/VlitherKills");
                        values.put(MediaStore.Images.Media.IS_PENDING, 1);
                        Uri uri = resolver.insert(
                                MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values);
                        if (uri == null) return;
                        OutputStream os = resolver.openOutputStream(uri);
                        if (os != null) {
                            try {
                                writePhoto(os, marked, png, format);
                            } finally {
                                os.close();
                            }
                        }
                        values.clear();
                        values.put(MediaStore.Images.Media.IS_PENDING, 0);
                        resolver.update(uri, values, null, null);
                    } else {
                        if (checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) !=
                                PackageManager.PERMISSION_GRANTED) {
                            return;
                        }
                        File dir = new File(
                                Environment.getExternalStoragePublicDirectory(
                                        Environment.DIRECTORY_PICTURES),
                                "VlitherKills");
                        if (!dir.exists()) dir.mkdirs();
                        FileOutputStream os = new FileOutputStream(new File(dir, name));
                        try {
                            writePhoto(os, marked, png, format);
                        } finally {
                            os.close();
                        }
                    }
                } catch (Exception e) {
                    Log.w("VlitherKills", "saveKillPhoto failed", e);
                } finally {
                    if (marked != null) marked.recycle();
                }
            }
        });
    }
}
