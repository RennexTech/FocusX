"""
FocusX v20.2 - Deep Work Protocol
Pomodoro + keyboard/mouse lock + sleep lock + NTP time + analogue clock
+ floating desktop clock. Single file. Build with build.bat (Nuitka + Zig).

v20.2 changes
  - one break length (no short/long), no emergency phrase, wake time 04:00
  - settings live in a tab inside the window
  - palette is white / blue / green / red only (no orange)
  - smaller block-screen text (adjustable)
  - adjustable main clock size
  - floating, transparent, always-on-top, pinnable analogue clock with numbers
"""
import sys
import os
import json
import math
import socket
import struct
import random
import threading
import time
import datetime as dt
import tkinter as tk
from tkinter import messagebox

import psutil
from pynput import mouse, keyboard

try:
    import winsound
except ImportError:  # non-Windows (dev only)
    winsound = None

APP_NAME = "FocusX"
VERSION = "v20.2"
SETTINGS_VER = 202
BASE_DIR = os.path.dirname(os.path.abspath(__file__))
DATA_DIR = os.path.join(os.environ.get("APPDATA", os.path.expanduser("~")), APP_NAME)
SETTINGS_FILE = os.path.join(DATA_DIR, "settings.json")
LOCK_PORT = 48653

DEFAULTS = {
    "ver": SETTINGS_VER,
    "work_min": 37,
    "break_sec": 120,
    "warn_seconds": 20,
    "sleep_enabled": True,
    "sleep_time": "23:00",
    "wake_time": "04:00",
    "use_ntp": True,
    "ntp_server": "pool.ntp.org",
    "manual_offset_min": 0.0,
    "autostart": True,
    "autostart_seconds": 7,
    "sound": True,
    "start_minimized": False,
    "clock_scale": 75,       # main analogue clock, % of the available area
    "block_scale": 60,       # block-screen text size, %
    "float_on": True,
    "float_size": 260,       # px
    "float_opacity": 90,     # %
    "float_pinned": False,   # pinned = locked in place + click-through
    "float_face": False,     # dark disc behind the numbers
    "float_digital": True,   # digital time + date under the clock
    "float_x": None,
    "float_y": None,
    "stats": {"date": "", "focus_sec": 0.0, "sessions": 0},
}

# ---- palette: white / blue / green / red ----
BG = "#121212"
PANEL = "#1a1a1a"
BAR = "#0e0e0e"
OV_BG = "#0a0a0a"
BLUE = "#00e5ff"
BLUE2 = "#448aff"
BLUE_SOFT = "#82b1ff"
GREEN = "#2e7d32"      # buttons
GREEN_T = "#00e676"    # text
RED = "#c62828"        # buttons
RED_T = "#ff1744"      # text
MUTED = "#888888"
COL = {"IDLE": BLUE, "FOCUS": BLUE, "BREAK": RED_T, "SLEEP": BLUE2}

FUNNY = [
    "STEP AWAY FROM THE BOX.",
    "YOUR KEYBOARD IS NOW A PAPERWEIGHT.",
    "BRAIN REBOOT IN PROGRESS...",
    "THE COMPUTER MISSES YOU, BUT I DO NOT CARE.",
    "GO STARE AT A TREE OR SOMETHING.",
    "ACCESS DENIED. REASON: YOU ARE TIRED.",
    "DRINK WATER. STRETCH. BLINK.",
]


# ----------------------------------------------------------------- helpers
def load_settings():
    s = json.loads(json.dumps(DEFAULTS))
    try:
        with open(SETTINGS_FILE, "r", encoding="utf-8") as f:
            saved = json.load(f)
        saved_ver = int(saved.get("ver", 0))
        for k, v in saved.items():
            if k in s:
                s[k] = v
        if "break_min" in saved and "break_sec" not in saved:
            s["break_sec"] = int(float(saved["break_min"]) * 60)
        if saved_ver < SETTINGS_VER:
            s["wake_time"] = "04:00"  # new default wake time, applied once
    except Exception:
        pass
    s["ver"] = SETTINGS_VER
    return s


def save_settings(s):
    try:
        os.makedirs(DATA_DIR, exist_ok=True)
        with open(SETTINGS_FILE, "w", encoding="utf-8") as f:
            json.dump(s, f, indent=2)
    except Exception:
        pass


def parse_hhmm(text):
    return dt.datetime.strptime(text.strip(), "%H:%M").time()


def fmt(seconds):
    seconds = max(0, int(seconds))
    h, rem = divmod(seconds, 3600)
    m, s = divmod(rem, 60)
    return f"{h:d}:{m:02d}:{s:02d}" if h else f"{m:02d}:{s:02d}"


def fmt_long(seconds):
    seconds = max(0, int(seconds))
    h, rem = divmod(seconds, 3600)
    m = rem // 60
    return f"{h}h {m:02d}m"


def next_occurrence(t, now):
    c = dt.datetime.combine(now.date(), t)
    if c <= now:
        c += dt.timedelta(days=1)
    return c


def ntp_offset(server, timeout=3.0):
    """Return (server_time - local_time) in seconds using a plain SNTP query."""
    packet = b"\x1b" + 47 * b"\0"
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(timeout)
    try:
        t0 = time.time()
        s.sendto(packet, (server, 123))
        data, _ = s.recvfrom(48)
        t3 = time.time()
    finally:
        s.close()
    if len(data) < 48:
        raise ValueError("short NTP reply")
    secs, frac = struct.unpack("!II", data[40:48])
    server_time = secs - 2208988800 + frac / 2 ** 32
    rtt = t3 - t0
    return (server_time + rtt / 2) - t3


class TimeSource:
    """Wall clock = system clock + NTP offset + manual adjustment."""

    def __init__(self, settings):
        self.s = settings
        self.offset = 0.0
        self.status = "System clock"
        self.wake = threading.Event()
        threading.Thread(target=self._loop, daemon=True).start()

    def now(self):
        return dt.datetime.fromtimestamp(
            time.time() + self.offset + float(self.s["manual_offset_min"]) * 60
        )

    def resync(self):
        self.wake.set()

    def _loop(self):
        while True:
            wait = 5
            if self.s["use_ntp"]:
                server = self.s["ntp_server"].strip() or "pool.ntp.org"
                try:
                    self.offset = ntp_offset(server)
                    self.status = f"NTP {server}  ({self.offset:+.2f}s)"
                    wait = 1800
                except Exception:
                    self.status = "NTP unreachable - using system clock"
                    wait = 60
            else:
                self.offset = 0.0
                self.status = "System clock"
            self.wake.wait(wait)
            self.wake.clear()


# ------------------------------------------------------------ analogue face
def draw_analog(c, cx, cy, r, now, accent, face=True, shadow=False, inner=None):
    """Draw an analogue clock with numbers. `shadow` adds a dark outline to
    everything so it stays readable on any wallpaper (floating clock)."""
    size = r * 2
    offs = ((-1, 0), (1, 0), (0, -1), (0, 1), (1, 1), (-1, -1))

    def ln(x1, y1, x2, y2, fill, width, cap="butt"):
        if shadow:
            c.create_line(x1, y1, x2, y2, fill="#000000", width=width + 3, capstyle=cap)
        c.create_line(x1, y1, x2, y2, fill=fill, width=width, capstyle=cap)

    def tx(x, y, text, fill, font):
        if shadow:
            for ox, oy in offs:
                c.create_text(x + ox * 1.5, y + oy * 1.5, text=text, fill="#000000", font=font)
        c.create_text(x, y, text=text, fill=fill, font=font)

    if face:
        c.create_oval(cx - r, cy - r, cx + r, cy + r, fill="#181818", outline="")
    else:
        c.create_oval(cx - r, cy - r, cx + r, cy + r, outline="#000000", width=5)
        c.create_oval(cx - r, cy - r, cx + r, cy + r, outline=accent, width=2)

    ro = r * 0.95
    for i in range(60):
        a = math.radians(i * 6)
        major = i % 5 == 0
        r1 = r * (0.86 if major else 0.91)
        ln(cx + ro * math.sin(a), cy - ro * math.cos(a),
           cx + r1 * math.sin(a), cy - r1 * math.cos(a),
           "#dddddd" if major else ("#999999" if shadow else "#555555"), 3 if major else 1)

    nf = ("Segoe UI", -max(9, int(size / 15)), "bold")
    for n in range(1, 13):
        a = math.radians(n * 30)
        tx(cx + r * 0.74 * math.sin(a), cy - r * 0.74 * math.cos(a), str(n), "#eeeeee", nf)

    if inner:
        inner()

    sec = now.second + now.microsecond / 1e6
    mn = now.minute + sec / 60
    hr = (now.hour % 12) + mn / 60

    def hand(deg, length, width, col, tail=0.12):
        a = math.radians(deg)
        sa, ca = math.sin(a), math.cos(a)
        ln(cx - length * tail * sa, cy + length * tail * ca,
           cx + length * sa, cy - length * ca, col, width, "round")

    hand(hr * 30, r * 0.50, max(4, int(size / 55)), "#ffffff")
    hand(mn * 6, r * 0.75, max(3, int(size / 90)), "#ffffff")
    hand(sec * 6, r * 0.86, max(1, int(size / 240)), accent, 0.2)
    d = max(4, int(size / 55))
    c.create_oval(cx - d, cy - d, cx + d, cy + d, fill=accent, outline="")


# ------------------------------------------------------------ floating clock
class FloatClock:
    """Borderless, transparent, always-on-top analogue clock on the desktop."""
    KEY = "#010101"  # colour that becomes see-through

    def __init__(self, app):
        self.app = app
        self.win = None
        self.cv = None
        self.drag = None

    def _make(self):
        w = tk.Toplevel(self.app.root)
        w.overrideredirect(True)
        w.configure(bg=self.KEY)
        w.attributes("-topmost", True)
        try:
            w.attributes("-transparentcolor", self.KEY)
        except tk.TclError:
            pass
        self.cv = tk.Canvas(w, bg=self.KEY, highlightthickness=0, bd=0)
        self.cv.pack(fill="both", expand=True)
        self.cv.bind("<ButtonPress-1>", self._press)
        self.cv.bind("<B1-Motion>", self._move)
        self.cv.bind("<ButtonRelease-1>", self._release)
        self.cv.bind("<Button-3>", self._menu)
        self.cv.bind("<MouseWheel>", self._wheel)
        self.win = w

    def apply(self):
        s = self.app.s
        if not s["float_on"]:
            if self.win is not None:
                self.win.withdraw()
            return
        if self.win is None:
            self._make()
        S = int(s["float_size"])
        H = S + (int(S * 0.25) if s["float_digital"] else 0)
        sw, sh = self.win.winfo_screenwidth(), self.win.winfo_screenheight()
        x, y = s["float_x"], s["float_y"]
        if x is None or y is None or not (-S < x < sw) or not (-20 < y < sh - 20):
            x, y = sw - S - 40, 60
            s["float_x"], s["float_y"] = x, y
        self.win.geometry(f"{S}x{H}+{int(x)}+{int(y)}")
        self.win.attributes("-alpha", max(0.2, min(1.0, float(s["float_opacity"]) / 100.0)))
        self.win.deiconify()
        self.win.attributes("-topmost", True)
        self.win.update_idletasks()
        self._clickthrough(bool(s["float_pinned"]))

    def _clickthrough(self, on):
        """Pinned = mouse clicks pass straight through to whatever is under it."""
        try:
            import ctypes
            u = ctypes.windll.user32
            wid = self.win.winfo_id()
            hwnd = u.GetParent(wid) or wid
            style = u.GetWindowLongW(hwnd, -20)
            style |= 0x80000  # WS_EX_LAYERED
            style = (style | 0x20) if on else (style & ~0x20)  # WS_EX_TRANSPARENT
            u.SetWindowLongW(hwnd, -20, style)
        except Exception:
            pass

    def draw(self, now, accent):
        s = self.app.s
        if self.win is None or not s["float_on"]:
            return
        c = self.cv
        c.delete("all")
        S = int(s["float_size"])
        cx = cy = S / 2
        r = S * 0.47
        draw_analog(c, cx, cy, r, now, accent, face=bool(s["float_face"]), shadow=True)
        if s["float_digital"]:
            f1 = ("Verdana", -max(10, int(S * 0.10)), "bold")
            f2 = ("Segoe UI", -max(9, int(S * 0.055)))
            for text, y, font, col in ((now.strftime("%H:%M:%S"), S * 1.03, f1, "#ffffff"),
                                       (now.strftime("%a %d %b %Y"), S * 1.16, f2, "#cccccc")):
                for ox, oy in ((-1, 0), (1, 0), (0, -1), (0, 1), (1, 1), (-1, -1)):
                    c.create_text(cx + ox * 1.5, y + oy * 1.5, text=text, fill="#000000", font=font)
                c.create_text(cx, y, text=text, fill=col, font=font)

    # ---- mouse: drag / right-click menu / wheel resize
    def _press(self, e):
        if self.app.s["float_pinned"]:
            return
        self.drag = (e.x_root - self.win.winfo_x(), e.y_root - self.win.winfo_y())

    def _move(self, e):
        if self.drag and not self.app.s["float_pinned"]:
            self.win.geometry(f"+{e.x_root - self.drag[0]}+{e.y_root - self.drag[1]}")

    def _release(self, e):
        if self.drag:
            self.drag = None
            self.app.s["float_x"] = self.win.winfo_x()
            self.app.s["float_y"] = self.win.winfo_y()
            save_settings(self.app.s)

    def _wheel(self, e):
        if self.app.s["float_pinned"]:
            return
        step = 20 if e.delta > 0 else -20
        self.app.s["float_size"] = max(120, min(700, int(self.app.s["float_size"]) + step))
        self.apply()

    def _menu(self, e):
        m = tk.Menu(self.win, tearoff=0, bg=PANEL, fg="white", activebackground=BLUE,
                    activeforeground="black", bd=0)

        def pin():
            self.app.s["float_pinned"] = True
            self.apply()

        def size(d):
            self.app.s["float_size"] = max(120, min(700, int(self.app.s["float_size"]) + d))
            self.apply()

        def hide():
            self.app.s["float_on"] = False
            self.apply()

        m.add_command(label="Pin here (click-through)", command=pin)
        m.add_command(label="Bigger", command=lambda: size(30))
        m.add_command(label="Smaller", command=lambda: size(-30))
        m.add_separator()
        m.add_command(label="Hide clock", command=hide)
        try:
            m.tk_popup(e.x_root, e.y_root)
        finally:
            m.grab_release()


# --------------------------------------------------------------------- app
class FocusX:
    def __init__(self):
        self.s = load_settings()
        self.clock = TimeSource(self.s)

        self.root = tk.Tk()
        self.root.title(f"FocusX - Deep Work Protocol")
        self.root.configure(bg=BG)
        try:
            self.root.iconbitmap(os.path.join(BASE_DIR, "cherry.ico"))
        except Exception:
            pass
        w, h = 1040, 640
        sw, sh = self.root.winfo_screenwidth(), self.root.winfo_screenheight()
        self.root.geometry(f"{w}x{h}+{(sw - w) // 2}+{(sh - h) // 2}")
        self.root.minsize(900, 600)
        self.root.protocol("WM_DELETE_WINDOW", self.on_close)

        # state
        self.state = "IDLE"  # IDLE FOCUS BREAK SLEEP
        self.paused = False
        self.remaining = 0.0
        self.phase_total = 1.0
        self.deadline = 0.0
        self.sessions_done = 0
        self.last_tick = time.monotonic()
        self.last_save = time.monotonic()
        self.sleep_warned_for = None
        self.sleep_start = None
        self.warned = set()
        self.autostart_deadline = (
            time.monotonic() + int(self.s["autostart_seconds"]) if self.s["autostart"] else None
        )

        # blocking
        self.blocked = False
        self.mouse_l = None
        self.kb_l = None
        self.overlay = None
        self.break_text = ""

        # ui bookkeeping
        self.tab = "focus"
        self._building = False
        self.entries = {}
        self.checks = {}

        self.float = FloatClock(self)
        self.build_ui()
        self.show_tab("focus")
        if self.s["start_minimized"]:
            self.root.iconify()
        self.float.apply()
        self.tick()

    # ------------------------------------------------------------- UI
    def build_ui(self):
        r = self.root

        # tab bar
        bar = tk.Frame(r, bg=BAR)
        bar.pack(fill="x")
        self.tab_btns = {}
        for key, text in (("focus", "FOCUS"), ("settings", "SETTINGS")):
            box = tk.Frame(bar, bg=BAR)
            box.pack(side="left", padx=(14 if key == "focus" else 0, 0))
            lbl = tk.Label(box, text=text, font=("Segoe UI", 10, "bold"), bg=BAR, fg=MUTED,
                           padx=20, pady=10, cursor="hand2")
            lbl.pack()
            ul = tk.Frame(box, bg=BAR, height=3)
            ul.pack(fill="x")
            lbl.bind("<Button-1>", lambda e, k=key: self.show_tab(k))
            self.tab_btns[key] = (lbl, ul)
        tk.Label(bar, text=f"FocusX {VERSION}", font=("Segoe UI", 9), bg=BAR, fg="#555555").pack(
            side="right", padx=16)

        body = tk.Frame(r, bg=BG)
        body.pack(fill="both", expand=True)
        self.page_focus = tk.Frame(body, bg=BG)
        self.page_set = tk.Frame(body, bg=PANEL)

        # ---- focus page
        pf = self.page_focus
        pf.columnconfigure(0, weight=1)
        pf.columnconfigure(1, weight=0)
        pf.rowconfigure(0, weight=1)

        self.canvas = tk.Canvas(pf, bg=BG, highlightthickness=0)
        self.canvas.grid(row=0, column=0, sticky="nsew")

        p = tk.Frame(pf, bg=PANEL, width=380)
        p.grid(row=0, column=1, sticky="ns")
        p.grid_propagate(False)
        p.pack_propagate(False)

        self.state_lbl = tk.Label(p, text="STANDBY", font=("Segoe UI", 20, "bold"), fg=COL["IDLE"], bg=PANEL)
        self.state_lbl.pack(pady=(30, 0))
        self.time_lbl = tk.Label(p, text="00:00", font=("Verdana", 54, "bold"), fg="#555555", bg=PANEL)
        self.time_lbl.pack(pady=(5, 0))
        self.sub_lbl = tk.Label(p, text="", font=("Segoe UI", 11), fg="#aaaaaa", bg=PANEL, wraplength=340)
        self.sub_lbl.pack(pady=(0, 15))

        bf = tk.Frame(p, bg=PANEL)
        bf.pack(pady=5)
        self.main_btn = tk.Button(bf, text="START", width=12, command=self.on_main, bg=GREEN, fg="white",
                                  relief="flat", font=("Segoe UI", 10, "bold"), cursor="hand2",
                                  activebackground=GREEN, activeforeground="white")
        self.main_btn.grid(row=0, column=0, padx=6, pady=4)
        self.reset_btn = tk.Button(bf, text="RESET", width=12, command=self.reset, bg=RED, fg="white",
                                   relief="flat", font=("Segoe UI", 10, "bold"), cursor="hand2",
                                   activebackground=RED, activeforeground="white")
        self.reset_btn.grid(row=0, column=1, padx=6, pady=4)
        self.float_btn = tk.Button(bf, text="FLOAT CLOCK", width=26, command=self.toggle_float, bg="#2a2a2a",
                                   fg="white", relief="flat", font=("Segoe UI", 10, "bold"), cursor="hand2",
                                   activebackground="#333333", activeforeground="white")
        self.float_btn.grid(row=1, column=0, columnspan=2, pady=4)

        tk.Frame(p, bg="#333333", height=1).pack(fill="x", padx=25, pady=18)

        def info(color="#cccccc", size=10):
            l = tk.Label(p, text="", font=("Segoe UI", size), fg=color, bg=PANEL, wraplength=340, justify="center")
            l.pack(pady=3)
            return l

        self.auto_lbl = info(BLUE)
        self.stats_lbl = info("#ffffff", 11)
        self.sleep_lbl = info(BLUE_SOFT)
        self.date_lbl = info("#aaaaaa")
        self.ntp_lbl = info("#777777", 9)

    def show_tab(self, name):
        if name == "settings" and self.state in ("BREAK", "SLEEP"):
            return
        self.tab = name
        self.page_focus.pack_forget()
        self.page_set.pack_forget()
        if name == "settings":
            self.build_settings()
            self.page_set.pack(fill="both", expand=True)
        else:
            self.page_focus.pack(fill="both", expand=True)
        for k, (lbl, ul) in self.tab_btns.items():
            on = k == name
            lbl.config(fg=BLUE if on else MUTED)
            ul.config(bg=BLUE if on else BAR)

    def toggle_float(self):
        self.s["float_on"] = not self.s["float_on"]
        self.float.apply()

    # ------------------------------------------------------- settings tab
    def build_settings(self):
        self._building = True
        pg = self.page_set
        for w in pg.winfo_children():
            w.destroy()
        self.entries = {}
        self.checks = {}
        pg.columnconfigure((0, 1, 2), weight=1, uniform="c")
        pg.rowconfigure(0, weight=1)
        cols = []
        for i in range(3):
            f = tk.Frame(pg, bg=PANEL)
            f.grid(row=0, column=i, sticky="nsew", padx=(26 if i == 0 else 12, 26 if i == 2 else 12))
            cols.append(f)
        a, b, c = cols

        self._card(a, "TIMER")
        self._row_entry(a, "Focus (minutes)", "work_min", "int", 1, 240)
        self._row_entry(a, "Break (SECONDS)", "break_sec", "int", 1, 1800)
        self._row_entry(a, "Beep warning before break (sec, 0=off)", "warn_seconds", "int", 0, 600)
        self._row_check(a, "Auto-start focus on launch", "autostart")
        self._card(a, "SLEEP")
        self._row_check(a, "Enable sleep lock", "sleep_enabled")
        self._row_entry(a, "Sleep time (HH:MM, 24h)", "sleep_time", "time")
        self._row_entry(a, "Wake time (HH:MM, 24h)", "wake_time", "time")
        self._card(a, "OTHER")
        self._row_check(a, "Sounds", "sound")
        self._row_check(a, "Start minimized", "start_minimized")

        self._card(b, "TIME")
        self._row_check(b, "Sync time with NTP", "use_ntp")
        self._row_entry(b, "NTP server", "ntp_server", "str", width=16)
        self._row_entry(b, "Manual time adjust (minutes)", "manual_offset_min", "float")
        self._card(b, "LOOK")
        self._row_slider(b, "Main clock size", "clock_scale", 30, 100, "%")
        self._row_slider(b, "Block screen text size", "block_scale", 30, 120, "%")

        self._card(c, "FLOATING CLOCK")
        self._row_check(c, "Show floating clock", "float_on", live=True)
        self._row_slider(c, "Size", "float_size", 120, 700, "px")
        self._row_slider(c, "Opacity", "float_opacity", 20, 100, "%")
        self._row_check(c, "Pin (locked + click-through)", "float_pinned", live=True)
        self._row_check(c, "Dark face behind numbers", "float_face", live=True)
        self._row_check(c, "Show digital time + date", "float_digital", live=True)
        tk.Button(c, text="RESET POSITION", command=self._reset_float_pos, bg="#2a2a2a", fg="white",
                  relief="flat", font=("Segoe UI", 9, "bold"), cursor="hand2", width=18,
                  activebackground="#333333", activeforeground="white").pack(anchor="w", pady=(8, 4))
        tk.Label(c, text="Drag to move, scroll to resize, right-click for the menu. "
                         "Pinned clocks ignore the mouse, so unpin here to move it.",
                 fg="#777777", bg=PANEL, font=("Segoe UI", 9), wraplength=300, justify="left").pack(anchor="w")

        foot = tk.Frame(pg, bg=PANEL)
        foot.grid(row=1, column=0, columnspan=3, sticky="ew", pady=(6, 14))
        foot.columnconfigure(0, weight=1)
        inner = tk.Frame(foot, bg=PANEL)
        inner.grid(row=0, column=0)
        tk.Button(inner, text="SAVE", command=self.save_settings_page, bg=GREEN, fg="white", relief="flat",
                  width=18, font=("Segoe UI", 10, "bold"), cursor="hand2",
                  activebackground=GREEN, activeforeground="white").pack(side="left", padx=8)
        tk.Button(inner, text="BACK", command=lambda: self.show_tab("focus"), bg="#333333", fg="white",
                  relief="flat", width=18, font=("Segoe UI", 10, "bold"), cursor="hand2",
                  activebackground="#3a3a3a", activeforeground="white").pack(side="left", padx=8)
        self.save_msg = tk.Label(foot, text="Duration changes apply from the next phase.", fg="#777777",
                                 bg=PANEL, font=("Segoe UI", 9))
        self.save_msg.grid(row=1, column=0, pady=(8, 0))
        self._building = False

    def _card(self, parent, title):
        tk.Label(parent, text=title, font=("Segoe UI", 10, "bold"), fg=BLUE, bg=PANEL).pack(
            anchor="w", pady=(16, 3))
        tk.Frame(parent, bg="#2c2c2c", height=1).pack(fill="x", pady=(0, 6))

    def _row_entry(self, parent, label, key, kind, lo=0, hi=0, width=11):
        f = tk.Frame(parent, bg=PANEL)
        f.pack(fill="x", pady=3)
        tk.Label(f, text=label, fg="#cccccc", bg=PANEL, font=("Segoe UI", 10), anchor="w").pack(side="left")
        e = tk.Entry(f, width=width, bg="#2a2a2a", fg="white", insertbackground="white", relief="flat",
                     justify="center", font=("Segoe UI", 10))
        e.insert(0, str(self.s[key]))
        e.pack(side="right", ipady=3)
        self.entries[key] = (e, kind, lo, hi, label)

    def _row_check(self, parent, label, key, live=False):
        v = tk.BooleanVar(value=bool(self.s[key]))
        cmd = (lambda k=key, vv=v: self.live(k, bool(vv.get()))) if live else None
        tk.Checkbutton(parent, text=label, variable=v, fg="#cccccc", bg=PANEL, selectcolor="#2a2a2a",
                       activebackground=PANEL, activeforeground="white", highlightthickness=0,
                       font=("Segoe UI", 10), anchor="w", command=cmd).pack(fill="x", pady=1)
        if not live:
            self.checks[key] = v

    def _row_slider(self, parent, label, key, lo, hi, unit):
        f = tk.Frame(parent, bg=PANEL)
        f.pack(fill="x", pady=2)
        tk.Label(f, text=f"{label} ({unit})", fg="#cccccc", bg=PANEL, font=("Segoe UI", 10), anchor="w").pack(
            side="left")
        sc = tk.Scale(f, from_=lo, to=hi, orient="horizontal", showvalue=True, length=140, bg=PANEL,
                      fg="#cccccc", troughcolor="#2a2a2a", highlightthickness=0, bd=0,
                      activebackground=BLUE, sliderrelief="flat", font=("Segoe UI", 9),
                      command=lambda val, k=key: self.live(k, int(float(val))))
        sc.set(int(self.s[key]))
        sc.pack(side="right")

    def live(self, key, val):
        """View settings apply instantly (no SAVE needed)."""
        if self._building:
            return
        self.s[key] = val
        if key.startswith("float_"):
            self.float.apply()

    def _reset_float_pos(self):
        self.s["float_x"] = None
        self.s["float_y"] = None
        self.float.apply()

    def flash(self, text, color):
        try:
            self.save_msg.config(text=text, fg=color)
            self.root.after(2500, lambda: self._unflash())
        except tk.TclError:
            pass

    def _unflash(self):
        try:
            self.save_msg.config(text="Duration changes apply from the next phase.", fg="#777777")
        except tk.TclError:
            pass

    def save_settings_page(self):
        new = {}
        for key, (e, kind, lo, hi, label) in self.entries.items():
            raw = e.get().strip()
            try:
                if kind == "time":
                    parse_hhmm(raw)
                    new[key] = raw
                elif kind == "int":
                    v = int(raw)
                    if not lo <= v <= hi:
                        raise ValueError(key)
                    new[key] = v
                elif kind == "float":
                    new[key] = float(raw)
                else:
                    new[key] = raw or "pool.ntp.org"
            except Exception:
                rng = f" ({lo}-{hi})" if kind == "int" else (" (HH:MM)" if kind == "time" else "")
                self.flash(f"Check '{label}'{rng}", RED_T)
                return
        self.s.update(new)
        for key, v in self.checks.items():
            self.s[key] = bool(v.get())
        self.sleep_warned_for = None
        save_settings(self.s)
        self.clock.resync()
        self.float.apply()
        self.flash("Saved.", GREEN_T)

    # ---------------------------------------------------------- drawing
    def draw_main(self, now):
        if self.tab != "focus" or self.root.state() == "iconic":
            return
        c = self.canvas
        c.delete("all")
        w, h = c.winfo_width(), c.winfo_height()
        size = min(w, h)
        if size < 100:
            return
        cx, cy = w / 2, h / 2
        scale = max(0.3, min(1.0, float(self.s["clock_scale"]) / 100.0))
        R = size * 0.46 * scale
        color = COL[self.state]
        rw = max(4, int(size * scale / 60))

        # progress ring
        c.create_oval(cx - R, cy - R, cx + R, cy + R, outline="#262626", width=rw)
        if self.state in ("FOCUS", "BREAK"):
            frac = max(0.0, min(1.0, self.remaining / self.phase_total))
        elif self.state == "SLEEP":
            frac = 1.0
        else:
            frac = 0.0
        if frac >= 0.999:
            c.create_oval(cx - R, cy - R, cx + R, cy + R, outline=color, width=rw)
        elif frac > 0:
            c.create_arc(cx - R, cy - R, cx + R, cy + R, start=90, extent=-360 * frac, style="arc",
                         outline=color, width=rw)

        r = R * 0.93
        S = r * 2

        def labels():
            label = {"IDLE": "STANDBY", "FOCUS": "PAUSED" if self.paused else "FOCUS",
                     "BREAK": "BREAK", "SLEEP": "SLEEPING"}[self.state]
            c.create_text(cx, cy - r * 0.32, text=label, fill=color,
                          font=("Segoe UI", -max(10, int(S / 17)), "bold"))
            c.create_text(cx, cy + r * 0.40, text=now.strftime("%H:%M:%S"), fill="#ffffff",
                          font=("Verdana", -max(10, int(S / 12.5)), "bold"))
            c.create_text(cx, cy + r * 0.54, text=now.strftime("%a %d %b %Y"), fill="#888888",
                          font=("Segoe UI", -max(9, int(S / 21))))

        draw_analog(c, cx, cy, r, now, color, face=True, inner=labels)

    def float_draw(self, now):
        self.float.draw(now, COL[self.state])

    def update_panel(self, now):
        st = self.state
        col = COL[st]
        self.state_lbl.config(text={"IDLE": "STANDBY", "FOCUS": "PAUSED" if self.paused else "DEEP FOCUS",
                                    "BREAK": "BREAK", "SLEEP": "SLEEP MODE"}[st],
                              fg="#ffffff" if (st == "FOCUS" and self.paused) else col)
        if st in ("FOCUS", "BREAK"):
            self.time_lbl.config(text=fmt(self.remaining), fg=col)
        elif st == "SLEEP":
            wake = next_occurrence(parse_hhmm(self.s["wake_time"]), now)
            self.time_lbl.config(text=fmt((wake - now).total_seconds()), fg=col)
        else:
            self.time_lbl.config(text=f"{int(self.s['work_min']):02d}:00", fg="#555555")

        w = int(self.s["warn_seconds"])
        if st == "FOCUS" and not self.paused and w > 0 and self.remaining <= w:
            self.sub_lbl.config(text=f"INPUT LOCK IN {int(math.ceil(self.remaining))}s - SAVE YOUR WORK!")
            self.time_lbl.config(fg=RED_T)
        elif st == "FOCUS":
            self.sub_lbl.config(text=f"Session {self.sessions_done + 1}  -  {int(self.s['break_sec'])}s break after this")
        elif st == "SLEEP":
            self.sub_lbl.config(text=f"Locked until {self.s['wake_time']}")
        elif st == "BREAK":
            self.sub_lbl.config(text="Input locked. Rest your eyes.")
        else:
            self.sub_lbl.config(text="Ready.")

        # buttons
        locked = st in ("BREAK", "SLEEP")
        if st == "IDLE":
            self.main_btn.config(text="START", bg=GREEN, activebackground=GREEN, state="normal")
        elif st == "FOCUS":
            self.main_btn.config(text="CONTINUE" if self.paused else "PAUSE",
                                 bg=GREEN if self.paused else "#333333",
                                 activebackground=GREEN if self.paused else "#3a3a3a", state="normal")
        else:
            self.main_btn.config(state="disabled", bg="#333333")
        self.reset_btn.config(state="disabled" if locked else "normal")
        on = bool(self.s["float_on"])
        self.float_btn.config(text="FLOAT CLOCK: ON" if on else "FLOAT CLOCK: OFF",
                              fg=BLUE if on else "#aaaaaa", state="disabled" if locked else "normal")

        # info
        if st == "IDLE" and self.autostart_deadline:
            left = max(0, int(math.ceil(self.autostart_deadline - time.monotonic())))
            self.auto_lbl.config(text=f"Launching in {left}s  (RESET to cancel)")
        else:
            self.auto_lbl.config(text="")
        stt = self.s["stats"]
        self.stats_lbl.config(text=f"Today: {stt['sessions']} sessions  |  {fmt_long(stt['focus_sec'])} focused")
        if self.s["sleep_enabled"]:
            if st == "SLEEP":
                self.sleep_lbl.config(text=f"Wake at {self.s['wake_time']}")
            else:
                ns = next_occurrence(parse_hhmm(self.s["sleep_time"]), now)
                self.sleep_lbl.config(text=f"Sleep at {self.s['sleep_time']}  (in {fmt_long((ns - now).total_seconds())})")
        else:
            self.sleep_lbl.config(text="Sleep lock: off")
        self.date_lbl.config(text=now.strftime("%A, %d %B %Y"))
        status = self.clock.status
        self.ntp_lbl.config(text=status,
                            fg=RED_T if "unreachable" in status else (GREEN_T if status.startswith("NTP") else "#777777"))

    # ------------------------------------------------------------- loop
    def tick(self):
        now = None
        try:
            now = self._logic()
        except Exception:
            pass
        if now is None:
            now = self.clock.now()
        for fn in (self.update_overlay, self.update_panel, self.draw_main, self.float_draw):
            try:
                fn(now)
            except Exception:
                pass
        self.root.after(100, self.tick)

    def _logic(self):
        mono = time.monotonic()
        dtm = min(mono - self.last_tick, 2.0)
        self.last_tick = mono
        now = self.clock.now()
        self.rollover_stats(now)

        # sleep window logic (no snooze, no escape)
        in_sleep = self.in_sleep_window(now)
        if in_sleep and self.state != "SLEEP":
            self.enter_sleep(now)
        elif self.state == "SLEEP" and not in_sleep:
            self.exit_sleep()

        # sleep warning (5 min before)
        if self.s["sleep_enabled"] and self.state != "SLEEP":
            ns = next_occurrence(parse_hhmm(self.s["sleep_time"]), now)
            if (ns - now).total_seconds() <= 300 and self.sleep_warned_for != ns:
                self.sleep_warned_for = ns
                self.beep([(900, 200), (700, 200), (900, 200)])

        if self.state == "IDLE":
            if self.autostart_deadline and mono >= self.autostart_deadline:
                self.autostart_deadline = None
                self.start_focus()
        elif self.state in ("FOCUS", "BREAK") and not self.paused:
            self.remaining = self.deadline - mono
            if self.state == "FOCUS":
                self.s["stats"]["focus_sec"] += dtm
                self.check_break_warning()
            if self.remaining <= 0:
                if self.state == "FOCUS":
                    self.finish_focus()
                else:
                    self.finish_break()

        if mono - self.last_save > 60:
            self.last_save = mono
            save_settings(self.s)
        return now

    # ---------------------------------------------------------- stats
    def rollover_stats(self, now):
        today = now.date().isoformat()
        if self.s["stats"].get("date") != today:
            self.s["stats"] = {"date": today, "focus_sec": 0.0, "sessions": 0}

    # ---------------------------------------------------------- phases
    def in_sleep_window(self, now):
        if not self.s["sleep_enabled"]:
            return False
        st, wt, t = parse_hhmm(self.s["sleep_time"]), parse_hhmm(self.s["wake_time"]), now.time()
        if st == wt:
            return False
        if st > wt:
            return t >= st or t < wt
        return st <= t < wt

    def start_focus(self):
        self.hide_overlay()
        self.unblock()
        self.state = "FOCUS"
        self.paused = False
        self.phase_total = max(1, int(self.s["work_min"])) * 60.0
        self.remaining = self.phase_total
        self.deadline = time.monotonic() + self.phase_total
        self.warned = set()
        self.beep([(800, 150), (1000, 150)])

    def check_break_warning(self):
        """Tri-beat when the break (input lock) is about to start."""
        w = int(self.s["warn_seconds"])
        if w <= 0 or self.remaining <= 0:
            return
        marks = [w] + ([10] if w > 10 else [])
        for m in marks:
            if self.remaining <= m and m not in self.warned:
                self.warned.add(m)
                self.beep([(1000, 120), (0, 80), (1000, 120), (0, 80), (1000, 120)], force=True)
                break

    def finish_focus(self):
        self.s["stats"]["sessions"] += 1
        self.sessions_done += 1
        save_settings(self.s)
        secs = max(1, int(self.s["break_sec"]))
        self.state = "BREAK"
        self.paused = False
        self.phase_total = float(secs)
        self.remaining = self.phase_total
        self.deadline = time.monotonic() + self.phase_total
        self.break_text = random.choice(FUNNY)
        self.show_tab("focus")
        self.show_overlay()
        self.block_inputs()
        self.beep([(600, 300), (500, 300)])

    def finish_break(self):
        self.start_focus()

    def enter_sleep(self, now):
        self.state = "SLEEP"
        self.paused = False
        self.sleep_start = now
        self.show_tab("focus")
        self.show_overlay()
        self.block_inputs()
        self.beep([(500, 400), (400, 400), (300, 600)])

    def exit_sleep(self):
        self.hide_overlay()
        self.unblock()
        self.sleep_warned_for = None
        self.state = "IDLE"
        self.start_focus()

    def on_main(self):
        if self.state == "IDLE":
            self.autostart_deadline = None
            self.start_focus()
        elif self.state == "FOCUS":
            if self.paused:
                self.deadline = time.monotonic() + self.remaining
                self.paused = False
            else:
                self.paused = True

    def reset(self):
        if self.state in ("BREAK", "SLEEP"):
            return
        self.autostart_deadline = None
        self.state = "IDLE"
        self.paused = False
        self.remaining = 0
        self.sessions_done = 0

    # --------------------------------------------------------- overlay
    def show_overlay(self):
        self.hide_overlay()
        o = tk.Toplevel(self.root)
        sw, sh = self.root.winfo_screenwidth(), self.root.winfo_screenheight()
        sc = max(0.3, float(self.s["block_scale"]) / 100.0)

        def px(div):  # pixel font size relative to screen height
            return -max(10, int(sh / div * sc))

        o.configure(bg=OV_BG)
        o.overrideredirect(True)
        o.geometry(f"{sw}x{sh}+0+0")
        o.attributes("-topmost", True)

        wrap = tk.Frame(o, bg=OV_BG)
        wrap.place(relx=0.5, rely=0.46, anchor="center")
        col = COL[self.state]
        self.ov_tag = tk.Label(wrap, text="", fg=col, bg=OV_BG, font=("Segoe UI", px(40), "bold"))
        self.ov_tag.pack()
        self.ov_title = tk.Label(wrap, text="", fg="#ffffff", bg=OV_BG, font=("Segoe UI", px(24), "bold"),
                                 wraplength=int(sw * 0.8), justify="center")
        self.ov_title.pack(pady=(12, 0))
        self.ov_timer = tk.Label(wrap, text="", fg=col, bg=OV_BG, font=("Verdana", px(12), "bold"))
        self.ov_timer.pack(pady=(16, 0))
        self.ov_bw = int(sw * 0.26)
        self.ov_bar = tk.Canvas(wrap, width=self.ov_bw, height=6, bg="#262626", highlightthickness=0)
        self.ov_bar.pack(pady=(24, 0))
        self.ov_clock = tk.Label(o, text="", fg="#8a8a8a", bg=OV_BG, font=("Segoe UI", px(30)))
        self.ov_clock.place(relx=0.5, rely=0.93, anchor="center")
        self.overlay = o
        o.focus_force()
        self.update_overlay(self.clock.now())

    def hide_overlay(self):
        if self.overlay is not None:
            try:
                self.overlay.destroy()
            except Exception:
                pass
        self.overlay = None

    def update_overlay(self, now):
        if self.overlay is None:
            return
        self.overlay.lift()
        self.overlay.attributes("-topmost", True)
        if self.state == "BREAK":
            col = GREEN_T if self.remaining <= 10 else COL["BREAK"]  # green = almost free
            frac = 1.0 - self.remaining / max(1.0, self.phase_total)
            self.ov_tag.config(text="MANDATORY BREAK", fg=col)
            self.ov_title.config(text=self.break_text)
            self.ov_timer.config(text=fmt(self.remaining), fg=col)
        elif self.state == "SLEEP":
            col = COL["SLEEP"]
            wake = next_occurrence(parse_hhmm(self.s["wake_time"]), now)
            left = (wake - now).total_seconds()
            total = max(1.0, (wake - (self.sleep_start or now)).total_seconds())
            frac = 1.0 - left / total
            self.ov_tag.config(text=f"SLEEP MODE  -  UNLOCKS AT {self.s['wake_time']}", fg=col)
            self.ov_title.config(text="GO TO SLEEP.")
            self.ov_timer.config(text=fmt(left), fg=col)
        else:
            return
        self.ov_bar.delete("all")
        self.ov_bar.create_rectangle(0, 0, self.ov_bw * max(0.0, min(1.0, frac)), 6, fill=col, outline="")
        self.ov_clock.config(text=now.strftime("%H:%M:%S"))

    # -------------------------------------------------------- blocking
    def block_inputs(self):
        if self.blocked:
            return
        self.blocked = True
        self.mouse_l = mouse.Listener(suppress=True)
        self.kb_l = keyboard.Listener(suppress=True)
        self.mouse_l.start()
        self.kb_l.start()
        threading.Thread(target=self._kill_taskmgr, daemon=True).start()

    def unblock(self):
        self.blocked = False
        for attr in ("mouse_l", "kb_l"):
            l = getattr(self, attr)
            if l:
                try:
                    l.stop()
                except Exception:
                    pass
                setattr(self, attr, None)

    def _kill_taskmgr(self):
        while self.blocked:
            for proc in psutil.process_iter(["name"]):
                try:
                    if (proc.info["name"] or "").lower() == "taskmgr.exe":
                        proc.kill()
                except (psutil.NoSuchProcess, psutil.AccessDenied):
                    pass
            time.sleep(0.5)

    # ----------------------------------------------------------- sound
    def beep(self, pattern, force=False):
        if (not self.s["sound"] and not force) or winsound is None:
            return

        def run():
            for f, d in pattern:
                try:
                    if f <= 0:
                        time.sleep(d / 1000.0)
                    else:
                        winsound.Beep(f, d)
                except Exception:
                    pass

        threading.Thread(target=run, daemon=True).start()

    # ------------------------------------------------------------ exit
    def on_close(self):
        if self.state in ("BREAK", "SLEEP"):
            return
        if self.state == "FOCUS" and not messagebox.askyesno("Quit FocusX", "A focus session is running. Quit anyway?"):
            return
        self.unblock()
        self.hide_overlay()
        save_settings(self.s)
        self.root.destroy()

    def run(self):
        self.root.mainloop()


def single_instance():
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        s.bind(("127.0.0.1", LOCK_PORT))
        return s
    except OSError:
        return None


if __name__ == "__main__":
    try:  # crisp text + correct screen size on high-DPI displays
        import ctypes
        ctypes.windll.shcore.SetProcessDpiAwareness(1)
    except Exception:
        pass
    lock = single_instance()
    if lock is None:
        sys.exit(0)  # already running (e.g. startup + manual launch)
    FocusX().run()
