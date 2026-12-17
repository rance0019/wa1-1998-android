package com.dsh.wa1;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.database.Cursor;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.BufferedOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayDeque;
import java.util.Arrays;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;

/**
 * Asset-less launcher.  The APK contains no game files.  The user supplies the
 * original game directory through Android's folder picker; the 24 required
 * files are copied into the same private directory that the native host uses
 * as its working directory.
 *
 * Existing installs upgraded from the bundled v0.4 APK already have that
 * directory populated, so they are recognized without importing again.
 */
public final class SplashActivity extends Activity {
    private static final String TAG = "WA1";
    private static final int REQ_PICK = 0x5741;
    private static final int MAX_SEARCH_DIRS = 2000;
    private static final int MAX_SEARCH_DEPTH = 4;

    private static final String[] REQUIRED = {
            "LEAFLOGO.pak", "WABG.pak", "WACA.pak", "WACAT.pak", "WACH.pak",
            "WACHP.pak", "WADAT.pak", "WAED.pak", "WAEG.pak", "WAEVE.pak",
            "WAFULL.dll", "WAHG.pak", "WAMES.pak", "WAMIX.dll", "WAOP.pak",
            "WAPAR.pak", "WAPCM.pak", "WASTF.pak", "WASWP.pak", "WASYS1.pak",
            "WASYS2.pak", "WATIT.pak", "WhiteAlbum-CD.wav", "WhiteAlbum-ZH.exe"
    };
    private static final String[] CHILD_PROJECTION = {
            Document.COLUMN_DOCUMENT_ID,
            Document.COLUMN_DISPLAY_NAME,
            Document.COLUMN_MIME_TYPE
    };

    private File gameDir;
    private TextView status;
    private Button startButton;
    private Button chooseButton;
    private ProgressBar progressBar;
    private volatile boolean importing;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        gameDir = new File(getFilesDir(), "game");
        buildUi();
        int have = countPresent();
        showIdle(have == REQUIRED.length
                ? "已找到全部 24 个游戏文件。\n点击“开始游戏”。"
                : "已找到 " + have + "/24 个游戏文件。\n请点击“选择游戏文件夹”导入。");
    }

    private void buildUi() {
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(Color.rgb(9, 14, 24));

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER_HORIZONTAL);
        root.setPadding(dp(24), dp(14), dp(24), dp(14));
        scroll.addView(root, new ScrollView.LayoutParams(
                ScrollView.LayoutParams.MATCH_PARENT,
                ScrollView.LayoutParams.WRAP_CONTENT));

        TextView title = new TextView(this);
        title.setText("白色相簿 1");
        title.setTextColor(Color.WHITE);
        title.setTextSize(26);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setGravity(Gravity.CENTER);
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("无资源版 · 需自备原版游戏文件");
        subtitle.setTextColor(Color.rgb(150, 165, 185));
        subtitle.setTextSize(13);
        subtitle.setGravity(Gravity.CENTER);
        root.addView(subtitle);

        status = new TextView(this);
        status.setTextColor(Color.rgb(225, 235, 248));
        status.setTextSize(15);
        status.setGravity(Gravity.CENTER);
        status.setLineSpacing(0, 1.2f);
        LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        slp.topMargin = dp(8);
        slp.bottomMargin = dp(6);
        root.addView(status, slp);

        progressBar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progressBar.setIndeterminate(true);
        progressBar.setVisibility(View.INVISIBLE);
        root.addView(progressBar, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(12)));

        LinearLayout buttons = new LinearLayout(this);
        buttons.setOrientation(LinearLayout.HORIZONTAL);
        startButton = makeButton("开始游戏");
        chooseButton = makeButton("选择游戏文件夹");
        LinearLayout.LayoutParams b1 = new LinearLayout.LayoutParams(
                0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        b1.setMargins(dp(4), dp(4), dp(4), 0);
        LinearLayout.LayoutParams b2 = new LinearLayout.LayoutParams(
                0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        b2.setMargins(dp(4), dp(4), dp(4), 0);
        buttons.addView(startButton, b1);
        buttons.addView(chooseButton, b2);
        root.addView(buttons);

        startButton.setOnClickListener(v -> startGame());
        chooseButton.setOnClickListener(v -> pickFolder());

        TextView hint = new TextView(this);
        hint.setText("需要 24 个原版文件（WhiteAlbum-ZH.exe、*.pak、*.dll、WhiteAlbum-CD.wav）。\n"
                + "请选择包含这些文件的文件夹（有 WhiteAlbum-ZH.exe 的那一层）。\n"
                + "文件会复制到应用私有目录，约需 600MB 可用空间；原文件不会被删除。\n"
                + "导入完成后存档/读档照常使用；以后每次打开这里点“开始游戏”。");
        hint.setTextColor(Color.rgb(150, 165, 185));
        hint.setTextSize(12);
        hint.setGravity(Gravity.CENTER);
        hint.setLineSpacing(0, 1.25f);
        LinearLayout.LayoutParams hlp = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
        hlp.topMargin = dp(8);
        root.addView(hint, hlp);

        setContentView(scroll);
    }

    private Button makeButton(String text) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        b.setTextSize(16);
        b.setMinHeight(0);
        b.setPadding(0, dp(8), 0, dp(8));
        return b;
    }

    private void showIdle(String message) {
        importing = false;
        progressBar.setIndeterminate(true);
        progressBar.setVisibility(View.INVISIBLE);
        chooseButton.setEnabled(true);
        startButton.setEnabled(allPresent());
        status.setText(message);
    }

    private void pickFolder() {
        if (importing) return;
        importing = true;
        startButton.setEnabled(false);
        chooseButton.setEnabled(false);
        progressBar.setVisibility(View.VISIBLE);
        progressBar.setIndeterminate(true);
        status.setText("请选择包含原版游戏文件的文件夹……");
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION
                | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        try {
            startActivityForResult(intent, REQ_PICK);
        } catch (ActivityNotFoundException e) {
            showIdle("系统文件选择器不可用。");
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQ_PICK) return;
        if (resultCode != RESULT_OK || data == null || data.getData() == null) {
            showIdle("未选择文件夹。");
            return;
        }
        Uri treeUri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(
                    treeUri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (Exception e) {
            Log.w(TAG, "persist tree permission", e);
        }
        beginImport(treeUri);
    }

    private void beginImport(Uri treeUri) {
        importing = true;
        startButton.setEnabled(false);
        chooseButton.setEnabled(false);
        progressBar.setVisibility(View.VISIBLE);
        progressBar.setIndeterminate(true);
        status.setText("正在查找游戏文件……");

        new Thread(() -> {
            try {
                final Map<String, Uri> found = findRequired(treeUri);
                if (found.size() < REQUIRED.length) {
                    final String message = missingMessage(found);
                    postUi(() -> showIdle(message));
                    return;
                }
                if (!gameDir.exists() && !gameDir.mkdirs()) {
                    throw new IOException("无法创建游戏目录");
                }
                postUi(() -> {
                    progressBar.setIndeterminate(false);
                    progressBar.setMax(REQUIRED.length);
                    progressBar.setProgress(0);
                    status.setText("正在复制游戏文件……");
                });
                for (int i = 0; i < REQUIRED.length; i++) {
                    final String name = REQUIRED[i];
                    final int step = i + 1;
                    File dest = new File(gameDir, name);
                    if (dest.isFile() && dest.length() > 0) continue;
                    final Uri src = found.get(name);
                    postUi(() -> {
                        String extra = name.endsWith(".wav") ? "（约 548MB，请稍候）" : "";
                        status.setText("正在复制 " + name + extra
                                + "（" + step + "/24）…");
                        progressBar.setProgress(step);
                    });
                    copyDocument(src, dest);
                }
                if (!allPresent()) throw new IOException("复制后游戏文件仍不完整");
                postUi(() -> showIdle(
                        "导入完成，已找到全部 24 个游戏文件。\n点击“开始游戏”。"));
            } catch (Exception e) {
                Log.e(TAG, "import failed", e);
                String message = e.getMessage();
                if (message == null || message.isEmpty()) {
                    message = e.getClass().getSimpleName();
                }
                final String finalMessage = message;
                postUi(() -> showIdle("导入失败：" + finalMessage));
            }
        }, "wa1-import").start();
    }

    /** Find all required document files under the selected tree (bounded depth). */
    private Map<String, Uri> findRequired(Uri treeUri) {
        Map<String, Uri> found = new HashMap<>();
        Set<String> remaining = new HashSet<>(Arrays.asList(REQUIRED));
        String rootId = DocumentsContract.getTreeDocumentId(treeUri);
        ArrayDeque<String> queue = new ArrayDeque<>();
        Set<String> visited = new HashSet<>();
        queue.add(rootId);
        int depth = 0;
        int dirs = 0;
        while (!queue.isEmpty() && depth < MAX_SEARCH_DEPTH
                && dirs < MAX_SEARCH_DIRS && !remaining.isEmpty()) {
            int levelSize = queue.size();
            for (int i = 0; i < levelSize && dirs < MAX_SEARCH_DIRS
                    && !remaining.isEmpty(); i++) {
                String dirId = queue.remove();
                if (!visited.add(dirId)) continue;
                dirs++;
                Uri children = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, dirId);
                try (Cursor cursor = getContentResolver().query(
                        children, CHILD_PROJECTION, null, null, null)) {
                    if (cursor == null) continue;
                    while (cursor.moveToNext()) {
                        String id = cursor.getString(0);
                        String name = cursor.getString(1);
                        String mime = cursor.getString(2);
                        if (id == null || name == null) continue;
                        if (Document.MIME_TYPE_DIR.equals(mime)) {
                            if (queue.size() < 5000) queue.add(id);
                        } else if (remaining.remove(name)) {
                            found.put(name, DocumentsContract.buildDocumentUriUsingTree(treeUri, id));
                            if (remaining.isEmpty()) break;
                        }
                    }
                }
            }
            depth++;
        }
        return found;
    }

    private String missingMessage(Map<String, Uri> found) {
        int missing = 0;
        StringBuilder names = new StringBuilder();
        for (String name : REQUIRED) {
            if (!found.containsKey(name)) {
                missing++;
                if (missing <= 6) {
                    if (names.length() > 0) names.append("、");
                    names.append(name);
                }
            }
        }
        StringBuilder message = new StringBuilder();
        message.append("没有找到全部 24 个游戏文件，缺少 ")
                .append(missing).append(" 个");
        if (names.length() > 0) {
            message.append("：").append(names);
            if (missing > 6) message.append(" 等");
        }
        message.append("\n请选择包含 WhiteAlbum-ZH.exe 的那层文件夹。");
        return message.toString();
    }

    private void copyDocument(Uri uri, File dest) throws IOException {
        File parent = dest.getParentFile();
        if (parent != null && !parent.exists() && !parent.mkdirs()) {
            throw new IOException("无法创建目录");
        }
        File tmp = new File(parent, dest.getName() + ".part");
        boolean ok = false;
        try {
            if (dest.exists() && !dest.delete()) {
                throw new IOException("无法覆盖 " + dest.getName());
            }
            try (InputStream in = getContentResolver().openInputStream(uri)) {
                if (in == null) throw new IOException("无法读取 " + dest.getName());
                try (OutputStream out = new BufferedOutputStream(
                        new FileOutputStream(tmp), 1 << 20)) {
                    byte[] buf = new byte[1 << 20];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                    out.flush();
                }
            }
            if (tmp.length() <= 0) throw new IOException("文件为空：" + dest.getName());
            if (!tmp.renameTo(dest)) throw new IOException("无法写入 " + dest.getName());
            ok = true;
        } finally {
            if (!ok) tmp.delete();
        }
    }

    private int countPresent() {
        int count = 0;
        for (String name : REQUIRED) {
            File f = new File(gameDir, name);
            if (f.isFile() && f.length() > 0) count++;
        }
        return count;
    }

    private boolean allPresent() {
        return countPresent() == REQUIRED.length;
    }

    private void startGame() {
        if (importing) return;
        if (!allPresent()) {
            showIdle("游戏文件不完整，请先选择原版游戏文件夹。");
            return;
        }
        startActivity(new Intent(this, GameActivity.class));
        finish();
    }

    private void postUi(Runnable action) {
        runOnUiThread(() -> {
            if (!isFinishing() && !isDestroyed()) action.run();
        });
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
