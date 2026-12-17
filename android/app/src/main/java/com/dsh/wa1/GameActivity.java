package com.dsh.wa1;

import android.content.Context;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.os.Bundle;
import android.util.Log;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;

/**
 * The controls are drawn in WindowManager windows with FLAG_NOT_TOUCHABLE.
 * That makes those windows purely visual; every touch goes to this Activity's
 * dispatchTouchEvent, where the control regions are handled before the game.
 * This avoids both the game SurfaceView swallowing control touches and touches
 * leaking into the game as unwanted mouse clicks.
 */
public class GameActivity extends SDLActivity {
    private static final String TAG = "WA1";
    private static final int T_NONE = 0, T_TAB = 1, T_PAD = 2, T_RIGHT = 3,
            T_LEFT = 4, T_CENTER = 5, T_HIDE = 6, T_PANEL = 7;

    private static native void nativeVirtualMove(int dx, int dy);
    private static native void nativeVirtualClick(int button);
    private static native void nativeVirtualClickCenter(int button);
    private static native void nativeVirtualCenter();

    private WindowManager wm;
    private View tabView, panelView, padView, pressedView;
    private Button rightBtn, leftBtn, centerBtn, hideBtn;
    private boolean tabAdded, panelAdded, panelShown;
    private int activeTarget = T_NONE;
    private float padLastX, padLastY, padDownX, padDownY;
    private boolean padMoved;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    @Override
    protected void onStart() {
        super.onStart();
        ensureVisuals();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) ensureVisuals();
    }

    @Override
    protected void onStop() {
        removeVisual(tabView, tabAdded);
        tabAdded = false;
        removeVisual(panelView, panelAdded);
        panelAdded = false;
        activeTarget = T_NONE;
        releasePressed();
        super.onStop();
    }

    private void ensureVisuals() {
        if (wm == null) wm = (WindowManager) getSystemService(Context.WINDOW_SERVICE);
        if (wm == null) return;
        if (getWindow().getDecorView().getWindowToken() == null) return;
        if (tabView == null) tabView = buildTab();
        if (panelView == null) panelView = buildPanel();
        if (!tabAdded) {
            try {
                wm.addView(tabView, visualParams(dp(24)));
                tabAdded = true;
            } catch (Exception e) {
                Log.e(TAG, "add mouse tab", e);
            }
        }
        if (panelShown && !panelAdded) {
            try {
                wm.addView(panelView, visualParams(dp(24)));
                panelAdded = true;
            } catch (Exception e) {
                Log.e(TAG, "add mouse panel", e);
            }
        }
    }

    private WindowManager.LayoutParams visualParams(int x) {
        WindowManager.LayoutParams lp = new WindowManager.LayoutParams(
                WindowManager.LayoutParams.WRAP_CONTENT,
                WindowManager.LayoutParams.WRAP_CONTENT,
                WindowManager.LayoutParams.TYPE_APPLICATION_PANEL,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                        | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN,
                PixelFormat.TRANSLUCENT);
        lp.gravity = Gravity.START | Gravity.CENTER_VERTICAL;
        lp.x = x;
        lp.y = 0;
        lp.token = getWindow().getDecorView().getWindowToken();
        return lp;
    }

    private void removeVisual(View v, boolean added) {
        if (wm != null && v != null && added) {
            try {
                wm.removeView(v);
            } catch (Exception e) {
                Log.e(TAG, "remove mouse visual", e);
            }
        }
    }

    private View buildTab() {
        TextView tab = new TextView(this);
        tab.setText("鼠标");
        tab.setTextColor(Color.WHITE);
        tab.setTextSize(12);
        tab.setGravity(Gravity.CENTER);
        tab.setBackgroundColor(Color.argb(170, 0, 0, 0));
        tab.setPadding(dp(4), dp(4), dp(4), dp(4));
        tab.setMinWidth(dp(48));
        tab.setMinHeight(dp(48));
        return tab;
    }

    private View buildPanel() {
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setBackgroundColor(Color.argb(150, 0, 0, 0));
        panel.setPadding(dp(3), dp(3), dp(3), dp(3));
        panel.setMinimumWidth(dp(82));

        TextView hint = new TextView(this);
        hint.setText("拖动移鼠标\n轻点=左键");
        hint.setTextColor(Color.WHITE);
        hint.setTextSize(10);
        hint.setGravity(Gravity.CENTER);
        hint.setPadding(0, dp(2), 0, dp(2));
        panel.addView(hint, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));

        padView = new View(this);
        padView.setBackgroundColor(Color.argb(0x66, 0xff, 0xff, 0xff));
        panel.addView(padView, new LinearLayout.LayoutParams(dp(76), dp(100)));

        rightBtn = makeButton("右键");
        leftBtn = makeButton("左键");
        centerBtn = makeButton("归中");
        hideBtn = makeButton("收起");
        panel.addView(rightBtn);
        panel.addView(leftBtn);
        panel.addView(centerBtn);
        panel.addView(hideBtn);
        return panel;
    }

    private Button makeButton(String text) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        b.setTextColor(Color.WHITE);
        b.setTextSize(12);
        b.setMinHeight(0);
        b.setMinWidth(0);
        b.setPadding(0, 0, 0, 0);
        b.setBackgroundColor(Color.argb(0x66, 0xff, 0xff, 0xff));
        b.setLayoutParams(new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(36)));
        return b;
    }

    private void togglePanel() {
        if (panelShown) hidePanel();
        else {
            panelShown = true;
            ensureVisuals();
        }
    }

    private void hidePanel() {
        panelShown = false;
        if (panelAdded) {
            removeVisual(panelView, true);
            panelAdded = false;
        }
    }

    private boolean hit(View v, MotionEvent e) {
        if (v == null) return false;
        int[] loc = new int[2];
        v.getLocationOnScreen(loc);
        float x = e.getRawX(), y = e.getRawY();
        return x >= loc[0] && x < loc[0] + v.getWidth()
                && y >= loc[1] && y < loc[1] + v.getHeight();
    }

    private void press(View v) {
        if (pressedView == v) return;
        releasePressed();
        pressedView = v;
        if (v != null) v.setAlpha(0.5f);
    }

    private void releasePressed() {
        if (pressedView != null) {
            pressedView.setAlpha(1f);
            pressedView = null;
        }
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent ev) {
        if (handleOverlayTouch(ev)) return true;
        return super.dispatchTouchEvent(ev);
    }

    private boolean handleOverlayTouch(MotionEvent ev) {
        int action = ev.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            activeTarget = T_NONE;
            if (panelShown && panelAdded) {
                if (hit(padView, ev)) {
                    activeTarget = T_PAD;
                    padDownX = padLastX = ev.getRawX();
                    padDownY = padLastY = ev.getRawY();
                    padMoved = false;
                    return true;
                }
                if (hit(rightBtn, ev)) { activeTarget = T_RIGHT; press(rightBtn); return true; }
                if (hit(leftBtn, ev)) { activeTarget = T_LEFT; press(leftBtn); return true; }
                if (hit(centerBtn, ev)) { activeTarget = T_CENTER; press(centerBtn); return true; }
                if (hit(hideBtn, ev)) { activeTarget = T_HIDE; press(hideBtn); return true; }
                if (hit(panelView, ev)) { activeTarget = T_PANEL; return true; }
            }
            if (tabAdded && hit(tabView, ev)) {
                activeTarget = T_TAB;
                press(tabView);
                return true;
            }
            return false;
        }
        if (activeTarget == T_NONE) return false;

        if (action == MotionEvent.ACTION_MOVE) {
            if (activeTarget == T_PAD) {
                float x = ev.getRawX(), y = ev.getRawY();
                float dx = x - padLastX, dy = y - padLastY;
                int ix = Math.round(dx), iy = Math.round(dy);
                if (ix != 0 || iy != 0) nativeVirtualMove(ix, iy);
                if (Math.abs(x - padDownX) + Math.abs(y - padDownY) > dp(3)) padMoved = true;
                padLastX = x;
                padLastY = y;
            }
            return true;
        }
        if (action == MotionEvent.ACTION_UP) {
            switch (activeTarget) {
                case T_PAD:
                    if (!padMoved && ev.getEventTime() - ev.getDownTime() < 300)
                        nativeVirtualClick(1);
                    break;
                case T_TAB:
                    if (hit(tabView, ev)) togglePanel();
                    break;
                case T_RIGHT:
                    if (hit(rightBtn, ev)) nativeVirtualClickCenter(3);
                    break;
                case T_LEFT:
                    if (hit(leftBtn, ev)) nativeVirtualClick(1);
                    break;
                case T_CENTER:
                    if (hit(centerBtn, ev)) nativeVirtualCenter();
                    break;
                case T_HIDE:
                    if (hit(hideBtn, ev)) hidePanel();
                    break;
                default:
                    break;
            }
            activeTarget = T_NONE;
            releasePressed();
            return true;
        }
        if (action == MotionEvent.ACTION_CANCEL) {
            activeTarget = T_NONE;
            releasePressed();
            return true;
        }
        return true;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        int keyCode = event.getKeyCode();
        if (keyCode == KeyEvent.KEYCODE_VOLUME_DOWN) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0)
                nativeVirtualClickCenter(3);
            return true;
        }
        if (keyCode == KeyEvent.KEYCODE_VOLUME_UP) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0)
                nativeVirtualClick(1);
            return true;
        }
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            if (event.getAction() == KeyEvent.ACTION_UP) nativeVirtualClickCenter(3);
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public void onBackPressed() {
        nativeVirtualClickCenter(3);
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}
