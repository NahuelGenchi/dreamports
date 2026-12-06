/*
 * Android Activity bridge for the Dreamports native launcher.
 * Loads SDL3 + libmain.so, configures display cutout short-edges mode,
 * exposes extracted nativeLibraryDir, and provides HTTPS requests to C via JNI.
 *
 * SPDX-License-Identifier: MIT
 */

package net.dreamports.launcher;

import android.os.Build;
import android.os.Bundle;
import android.view.WindowManager;
import java.io.ByteArrayOutputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import org.libsdl.app.SDLActivity;

public class DreamportsActivity extends SDLActivity {

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL3",
            "main"
        };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= 28 && getWindow() != null) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
    }

    public String getNativeLibDir() {
        return getApplicationInfo().nativeLibraryDir;
    }

    private static byte[] packResult(int status, String location, byte[] payload) {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        DataOutputStream dos = new DataOutputStream(out);
        byte[] locBytes = location != null ? location.getBytes(StandardCharsets.UTF_8) : new byte[0];
        byte[] bodyBytes = payload != null ? payload : new byte[0];
        try {
            dos.writeInt(status);
            dos.writeInt(locBytes.length);
            dos.write(locBytes);
            dos.writeInt(bodyBytes.length);
            dos.write(bodyBytes);
            dos.flush();
        } catch (IOException ignored) {
            return new byte[0];
        }
        return out.toByteArray();
    }

    public byte[] httpRequest(
        String method,
        String urlStr,
        String bearerToken,
        String acceptHeader,
        byte[] bodyBytes,
        int timeoutMs,
        int maxResponseBytes
    ) {
        if (urlStr == null || urlStr.isEmpty()) {
            return packResult(-1, null, "Empty HTTP URL.".getBytes(StandardCharsets.UTF_8));
        }
        int limit = maxResponseBytes > 0 ? maxResponseBytes : (2 * 1024 * 1024);
        int timeout = timeoutMs > 0 ? timeoutMs : 10000;
        HttpURLConnection conn = null;
        try {
            URL url = new URL(urlStr);
            conn = (HttpURLConnection) url.openConnection();
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(timeout);
            conn.setReadTimeout(timeout);
            conn.setRequestMethod(method != null && !method.isEmpty() ? method : "GET");
            conn.setRequestProperty("User-Agent", "dreamports-launcher/1.0");
            if (acceptHeader != null && !acceptHeader.isEmpty()) {
                conn.setRequestProperty("Accept", acceptHeader);
            }
            if (bearerToken != null && !bearerToken.isEmpty()) {
                conn.setRequestProperty("Authorization", "Bearer " + bearerToken);
            }
            if ("POST".equals(method) && bodyBytes != null) {
                conn.setDoOutput(true);
                conn.setRequestProperty("Content-Type", "application/json");
                conn.setFixedLengthStreamingMode(bodyBytes.length);
                try (OutputStream os = conn.getOutputStream()) {
                    os.write(bodyBytes);
                }
            }

            int status = conn.getResponseCode();
            String location = conn.getHeaderField("Location");
            InputStream stream = status >= 400 ? conn.getErrorStream() : conn.getInputStream();
            ByteArrayOutputStream buf = new ByteArrayOutputStream();
            if (stream != null) {
                try (InputStream in = stream) {
                    byte[] chunk = new byte[8192];
                    int total = 0;
                    int n;
                    while ((n = in.read(chunk)) >= 0) {
                        if (n == 0) continue;
                        if (total + n > limit) {
                            return packResult(-1, null, "HTTP response exceeded maximum size.".getBytes(StandardCharsets.UTF_8));
                        }
                        buf.write(chunk, 0, n);
                        total += n;
                    }
                }
            }
            return packResult(status, location, buf.toByteArray());
        } catch (Throwable err) {
            String msg = err.getMessage();
            if (msg == null || msg.isEmpty()) msg = err.getClass().getSimpleName();
            return packResult(-1, null, msg.getBytes(StandardCharsets.UTF_8));
        } finally {
            if (conn != null) conn.disconnect();
        }
    }
}
