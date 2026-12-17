#!/usr/bin/env python3
"""Local White Album trial page.

Serves a mobile page that embeds noVNC, streams the game's live audio (from the
host's WA1_AUDIO_CAPTURE raw PCM file) as MP3, and toggles the game's existing
"fast forward" menu state in memory (the Win32 menu bar itself is not drawn by
the current HLE).
"""
import http.server
import json
import mimetypes
import os
import shutil
import struct
import subprocess
import threading
import time
import urllib.parse

PORT = int(os.environ.get("WA1_TRIAL_PORT", "6090"))
NOVNC = os.environ.get("WA1_NOVNC_URL",
                       "http://127.0.0.1:6080/vnc.html?autoconnect=true&resize=scale")
NOVNC_ROOT = "/usr/share/novnc"
TRIAL_PAGE = "/root/workspace/wa1-1998/trial_page.html"
VIEWER_PAGE = "/root/workspace/wa1-1998/trial_viewer.html"
AUDIO_FILE = os.environ.get("WA1_AUDIO_FILE", "/tmp/trial_audio.raw")
HOST_BIN = os.environ.get("WA1_TRIAL_HOST", "/root/workspace/wa1-1998/wa1_host15")
HOST_NAME = os.path.basename(HOST_BIN)
FFMPEG = shutil.which("ffmpeg") or "/usr/bin/ffmpeg"

FF_MENU = 40038
FLAG_FAST = 0x473754
FLAG_ACTIVE = 0x473755
FLAG_NO = 0x473756
FLAG_CTRL = 0x473757


def _game_pid():
    for name in os.listdir("/proc"):
        if not name.isdigit():
            continue
        try:
            comm = open("/proc/%s/comm" % name).read().strip()
        except OSError:
            continue
        # In this proot the exe link points at the loader library, while comm
        # still carries the recompiled host's own name.
        if comm == HOST_NAME:
            return int(name)
    return None


def _sym_addr(name):
    try:
        out = subprocess.check_output(["nm", "-n", HOST_BIN], text=True, errors="replace")
    except Exception:
        return None
    for line in out.splitlines():
        p = line.split()
        if len(p) >= 3 and p[2] == name:
            return int(p[0], 16)
    return None


def _game_mem(pid):
    base = None
    try:
        for line in open("/proc/%d/maps" % pid):
            p = line.split()
            if len(p) >= 6 and p[5].endswith("/" + HOST_NAME) and int(p[2], 16) == 0:
                base = int(p[0].split("-")[0], 16)
                break
    except OSError:
        return None
    if base is None:
        return None
    sym = _sym_addr("g_mem_base")
    if sym is None:
        return None
    try:
        with open("/proc/%d/mem" % pid, "rb", buffering=0) as f:
            f.seek(base + sym)
            guest_base = struct.unpack("<Q", f.read(8))[0]
    except OSError:
        return None
    return base, guest_base


def _ff_state():
    pid = _game_pid()
    if not pid:
        return {"ok": False, "error": "game not running"}
    mem = _game_mem(pid)
    if not mem:
        return {"ok": False, "error": "cannot locate game memory"}
    base, guest = mem
    try:
        with open("/proc/%d/mem" % pid, "rb", buffering=0) as f:
            f.seek(guest + FLAG_FAST)
            val = f.read(1)[0]
    except OSError:
        return {"ok": False, "error": "cannot read game memory"}
    return {"ok": True, "fast": val != 0, "pid": pid}


def _toggle_ff():
    pid = _game_pid()
    if not pid:
        return {"ok": False, "error": "game not running"}
    mem = _game_mem(pid)
    if not mem:
        return {"ok": False, "error": "cannot locate game memory"}
    base, guest = mem
    try:
        with open("/proc/%d/mem" % pid, "r+b", buffering=0) as f:
            f.seek(guest + FLAG_FAST)
            cur = f.read(1)[0]
            new = 0 if cur else 1
            # The l10n fast-forward hook also requires its window-active flag.
            # Set it (and clear the slightly different Ctrl-held state) so a
            # direct toggle behaves like the menu command in the main story.
            if new:
                f.seek(guest + FLAG_ACTIVE); f.write(b"\x01")
                f.seek(guest + FLAG_NO); f.write(b"\x00")
                f.seek(guest + FLAG_CTRL); f.write(b"\x00")
            f.seek(guest + FLAG_FAST); f.write(bytes([new]))
    except OSError:
        return {"ok": False, "error": "cannot write game memory"}
    return {"ok": True, "fast": new != 0, "pid": pid}


def _ff_footer():
    return f"requested menu command {FF_MENU} (not drawn yet)"


def _xdo_env():
    env = os.environ.copy()
    env.setdefault("DISPLAY", ":99")
    return env


def _pointer_xy():
    out = _xdo(["getmouselocation", "--shell"])
    return _parse_xy(out)


_GAME_WIN = None
_MOUSE_LOCK = threading.Lock()
CLICK_HOLD = float(os.environ.get("WA1_CLICK_HOLD", "0.12"))


def _parse_xy(out):
    vals = {}
    for line in out.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            vals[k] = v
    return int(vals["X"]), int(vals["Y"])


def _xdo(args, timeout=3):
    try:
        return subprocess.check_output(
            ["xdotool"] + args, env=_xdo_env(), text=True,
            timeout=timeout, stderr=subprocess.DEVNULL)
    except Exception:
        return ""


def _game_window():
    global _GAME_WIN
    if _GAME_WIN is None:
        out = _xdo(["search", "--class", HOST_NAME], timeout=2)
        if out.split():
            _GAME_WIN = out.split()[0]
    return _GAME_WIN


def _focus_game():
    win = _game_window()
    if win:
        _xdo(["windowfocus", "--sync", win], timeout=2)


def _mouse_move(dx, dy):
    dx = max(-1000, min(1000, int(dx)))
    dy = max(-1000, min(1000, int(dy)))
    with _MOUSE_LOCK:
        out = _xdo(["mousemove_relative", "--", str(dx), str(dy),
                    "getmouselocation", "--shell"], timeout=2)
    return _parse_xy(out) if out else _pointer_xy()


def _mouse_center():
    win = _game_window()
    args = (["windowfocus", "--sync", win] if win else []) + \
           ["mousemove", "640", "480", "getmouselocation", "--shell"]
    with _MOUSE_LOCK:
        out = _xdo(args, timeout=2)
    return _parse_xy(out) if out else _pointer_xy()


def _mouse_click(button, double=False):
    """One xdotool process: focus, a short hold, release, and read position."""
    button = int(button)
    win = _game_window()
    args = (["windowfocus", "--sync", win] if win else [])
    n = 2 if double else 1
    for i in range(n):
        args += ["mousedown", str(button), "sleep", str(CLICK_HOLD),
                 "mouseup", str(button)]
        if i + 1 < n:
            args += ["sleep", "0.08"]
    args += ["getmouselocation", "--shell"]
    with _MOUSE_LOCK:
        out = _xdo(args, timeout=4)
    return _parse_xy(out) if out else _pointer_xy()


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, fmt, *args):
        print("[trial] " + (fmt % args), flush=True)

    def _send(self, code, ctype, data):
        if isinstance(data, str):
            data = data.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def _serve_file(self, filename):
        try:
            with open(filename, "rb") as f:
                data = f.read()
        except OSError:
            self._send(404, "text/plain", "not found")
            return
        ctype = mimetypes.guess_type(filename)[0] or "application/octet-stream"
        if filename.endswith(".js"):
            ctype = "text/javascript; charset=utf-8"
        elif filename.endswith(".css"):
            ctype = "text/css; charset=utf-8"
        self._send(200, ctype, data)

    def _serve_novnc(self, path):
        rel = urllib.parse.unquote(path.lstrip("/"))
        root = os.path.realpath(NOVNC_ROOT)
        target = os.path.realpath(os.path.join(root, rel))
        if not target.startswith(root + os.sep) or not os.path.isfile(target):
            self._send(404, "text/plain", "not found")
            return
        self._serve_file(target)

    def do_GET(self):
        path = urllib.parse.urlsplit(self.path).path
        if path in ("/", "/index.html"):
            self._serve_file(TRIAL_PAGE)
        elif path == "/viewer.html":
            self._serve_file(VIEWER_PAGE)
        elif path == "/status":
            self._send(200, "application/json", json.dumps(_ff_state()))
        elif path == "/toggle_fast":
            self._send(200, "application/json", json.dumps(_toggle_ff()))
        elif path == "/pointer":
            try:
                x, y = _pointer_xy()
                self._send(200, "application/json", json.dumps({"ok": True, "x": x, "y": y}))
            except Exception as e:
                self._send(200, "application/json", json.dumps({"ok": False, "error": str(e)}))
        elif path == "/mouse_move":
            q = urllib.parse.parse_qs(urllib.parse.urlsplit(self.path).query)
            try:
                x, y = _mouse_move(q.get("dx", ["0"])[0], q.get("dy", ["0"])[0])
                self._send(200, "application/json", json.dumps({"ok": True, "x": x, "y": y}))
            except Exception as e:
                self._send(200, "application/json", json.dumps({"ok": False, "error": str(e)}))
        elif path == "/mouse_center":
            try:
                x, y = _mouse_center()
                self._send(200, "application/json", json.dumps({"ok": True, "x": x, "y": y}))
            except Exception as e:
                self._send(200, "application/json", json.dumps({"ok": False, "error": str(e)}))
        elif path in ("/mouse_click", "/mouse_double"):
            q = urllib.parse.parse_qs(urllib.parse.urlsplit(self.path).query)
            try:
                x, y = _mouse_click(q.get("button", ["1"])[0], path == "/mouse_double")
                self._send(200, "application/json", json.dumps({"ok": True, "x": x, "y": y}))
            except Exception as e:
                self._send(200, "application/json", json.dumps({"ok": False, "error": str(e)}))
        elif path == "/right_click":
            try:
                win = subprocess.check_output(
                    ["xdotool", "search", "--class", HOST_NAME], text=True).split()[0]
                subprocess.run(["xdotool", "windowfocus", "--sync", win], check=False)
                subprocess.run(["xdotool", "mousemove", "640", "480"], check=False)
                subprocess.run(["xdotool", "mousedown", "3"], check=False)
                time.sleep(0.35)
                subprocess.run(["xdotool", "mouseup", "3"], check=False)
                self._send(200, "application/json", '{"ok": true}')
            except Exception as e:
                self._send(200, "application/json",
                           json.dumps({"ok": False, "error": str(e)}))
        elif path == "/audio.mp3":
            self._audio()
        else:
            self._serve_novnc(path)

    def _audio(self):
        if not os.path.exists(AUDIO_FILE):
            self._send(503, "text/plain", "audio capture file not found")
            return
        self.send_response(200)
        self.send_header("Content-Type", "audio/mpeg")
        self.send_header("Transfer-Encoding", "chunked")
        self.send_header("Cache-Control", "no-store, no-cache")
        self.send_header("Connection", "close")
        self.end_headers()
        self.close_connection = True
        stop = threading.Event()
        proc = subprocess.Popen(
            [FFMPEG, "-hide_banner", "-loglevel", "error", "-flush_packets", "1",
             "-f", "s16le", "-ar", "44100", "-ac", "2", "-i", "pipe:0",
             "-c:a", "libmp3lame", "-b:a", "128k", "-f", "mp3", "pipe:1"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
            bufsize=0)

        def feed():
            try:
                with open(AUDIO_FILE, "rb", buffering=0) as f:
                    f.seek(0, os.SEEK_END)
                    while not stop.is_set():
                        data = f.read(8192)
                        if not data:
                            time.sleep(0.02)
                            continue
                        proc.stdin.write(data)
                        proc.stdin.flush()
            except Exception:
                pass
            try:
                proc.stdin.close()
            except Exception:
                pass

        threading.Thread(target=feed, daemon=True).start()
        try:
            while True:
                chunk = proc.stdout.read(4096)
                if not chunk:
                    break
                self.wfile.write(("%x\r\n" % len(chunk)).encode() + chunk + b"\r\n")
                self.wfile.flush()
            self.wfile.write(b"0\r\n\r\n")
        except (BrokenPipeError, ConnectionResetError, OSError):
            pass
        finally:
            stop.set()
            try:
                proc.terminate()
            except Exception:
                pass
            try:
                proc.wait(timeout=1)
            except Exception:
                pass


PAGE = r"""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>White Album 1 (1998) 试玩</title>
<style>
  :root { color-scheme: dark; }
  * { box-sizing: border-box; }
  body { margin:0; background:#11151c; color:#e8edf5; font-family: -apple-system, "Noto Sans CJK SC", sans-serif; }
  header { padding:10px 12px 6px; }
  h1 { font-size:17px; margin:0 0 4px; }
  .sub { color:#9aa7b8; font-size:12px; line-height:1.5; }
  .bar { display:flex; gap:8px; flex-wrap:wrap; align-items:center; padding:8px 12px; background:#18202b; position:sticky; top:0; z-index:5; }
  button, a.btn { border:1px solid #3b4a60; background:#233043; color:#e8edf5; border-radius:8px; padding:8px 12px; font-size:14px; text-decoration:none; }
  button:active, a.btn:active { background:#30405a; }
  #ff.on { background:#7a3a1e; border-color:#d66b39; }
  #audioState { color:#9aa7b8; font-size:12px; }
  #frameWrap { width:100%; background:#000; }
  iframe { display:block; width:100%; aspect-ratio:4/3; height:auto; border:0; background:#000; }
  audio { width:100%; margin:8px 0 0; }
  details { padding:8px 12px 16px; color:#b8c3d2; font-size:13px; line-height:1.6; }
  code { background:#1d2633; padding:1px 4px; border-radius:4px; }
  .note { color:#e2b56b; }
</style></head>
<body>
<header>
  <h1>White Album 1（1998 精汉版）试玩</h1>
  <div class="sub">画面通过 noVNC 传输；声音是游戏实时混音的 MP3 流。</div>
</header>
<div class="bar">
  <button id="ff" onclick="toggleFF()">快进：关</button>
  <button id="audioBtn" onclick="startAudio()">开启声音</button>
  <button onclick="rightClick()">打开存档菜单（右键）</button>
  <a class="btn" href="__NOVNC__" target="_blank" rel="noopener">全屏打开游戏画面</a>
  <span id="audioState"></span>
</div>
<div id="frameWrap">
  <iframe id="vnc" src="__NOVNC__" allowfullscreen></iframe>
</div>
<audio id="player" controls preload="none"></audio>
<details open>
  <summary>操作与说明</summary>
  <p><b>推进 / 选项：</b>在画面上用手指轻点或鼠标左键点击（文字区、按钮、剧情选项）。</p>
  <p><b>存档：</b>过了序章后，在正文画面点右键，菜单里选“保存游戏”，再选存档槽、确认。手机上长按画面可当作右键；若不行，建议用电脑鼠标或外接鼠标。</p>
  <p><b>读档：</b>“返回标题”后点“继续游戏”，选择存档槽并确认。当前已为你预先读入一个存档。</p>
  <p><b>快进：</b>原版在窗口顶部“白色相簿”菜单里有“快进”。移植层目前还没有绘制 Win32 顶部菜单栏，所以这里先用上面的等效按钮切换同一个游戏快进开关；遇到剧情选项时，请先把快进关掉再选。</p>
  <p><b>声音：</b>点“开启声音”或下方播放器的播放键。若无声，请确认手机音量、在浏览器中允许声音，或刷新后重试。</p>
  <p class="note">当前为开发/试玩版：音频走 SDL 混音后实时转码，标题菜单的顶部栏、字体/窗口大小等其他菜单项尚未移植。</p>
</details>
<script>
function setFF(on) {
  const b = document.getElementById('ff');
  b.textContent = '快进：' + (on ? '开' : '关');
  b.classList.toggle('on', on);
}
async function toggleFF() {
  try {
    const r = await fetch('/toggle_fast');
    const j = await r.json();
    if (!j.ok) { alert('快进切换失败: ' + j.error); return; }
    setFF(j.fast);
  } catch (e) { alert('快进切换失败'); }
}
async function refreshStatus() {
  try {
    const r = await fetch('/status');
    const j = await r.json();
    if (j.ok) setFF(j.fast);
  } catch (e) {}
}
async function rightClick() {
  try { await fetch('/right_click'); } catch (e) { alert('右键发送失败'); }
}
function startAudio() {
  const a = document.getElementById('player');
  a.src = '/audio.mp3?t=' + Date.now();
  a.play().then(() => document.getElementById('audioState').textContent = '声音播放中')
    .catch(() => document.getElementById('audioState').textContent = '请点播放器的播放键');
}
refreshStatus();
</script>
</body></html>
"""
PAGE = PAGE.replace("__NOVNC__", NOVNC)


if __name__ == "__main__":
    print("[trial] page http://127.0.0.1:%d/  audio=%s" % (PORT, AUDIO_FILE), flush=True)
    http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Handler).serve_forever()
