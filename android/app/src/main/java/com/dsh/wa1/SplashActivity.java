package com.dsh.wa1;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * First launch copies the game assets (including the CD WAV) out of the APK
 * into the app's private storage.  The native host runs with that directory as
 * its working directory.  Later launches skip the copy.
 */
public final class SplashActivity extends Activity {
    private static final String TAG = "WA1";
    private static final String ASSET_VERSION = ".wa1-assets-v1";
    private TextView status;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        status = new TextView(this);
        status.setBackgroundColor(Color.rgb(8, 12, 20));
        status.setTextColor(Color.WHITE);
        status.setGravity(Gravity.CENTER);
        status.setTextSize(20);
        status.setText("正在准备《白色相簿》……\n首次启动需复制约 600MB 资源，请稍候");
        setContentView(status);

        File gameDir = new File(getFilesDir(), "game");
        File marker = new File(gameDir, ASSET_VERSION);
        if (marker.isFile() && new File(gameDir, "WhiteAlbum-ZH.exe").isFile()) {
            startGame();
            return;
        }

        new Thread(() -> {
            try {
                gameDir.mkdirs();
                copyAssets("game", gameDir);
                if (!new File(gameDir, "WhiteAlbum-ZH.exe").isFile()) {
                    throw new IOException("游戏主程序没有解包出来");
                }
                try (OutputStream out = new FileOutputStream(marker)) {
                    out.write(1);
                }
                runOnUiThread(this::startGame);
            } catch (Exception e) {
                Log.e(TAG, "assets extraction failed", e);
                runOnUiThread(() -> status.setText("资源解包失败：" + e.getMessage()));
            }
        }, "wa1-assets").start();
    }

    private void startGame() {
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    private void copyAssets(String assetPath, File dest) throws IOException {
        String[] names = getAssets().list(assetPath);
        if (names == null) return;
        dest.mkdirs();
        for (String name : names) {
            String child = assetPath + "/" + name;
            String[] children = getAssets().list(child);
            File target = new File(dest, name);
            if (children != null && children.length > 0) {
                copyAssets(child, target);
            } else {
                copyAssetFile(child, target);
            }
        }
    }

    private void copyAssetFile(String assetPath, File target) throws IOException {
        File parent = target.getParentFile();
        if (parent != null) parent.mkdirs();
        try (InputStream in = getAssets().open(assetPath);
             OutputStream out = new FileOutputStream(target)) {
            byte[] buf = new byte[64 * 1024];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
        }
    }
}
