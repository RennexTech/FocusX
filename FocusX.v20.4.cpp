// FocusX v21 (WinAPI / C++) - Deep Work Protocol, native port of the tkinter version.
//
//  * Pomodoro: focus / break / sleep lock, keyboard + mouse block, NTP time, stats
//  * Floating digital timer (draggable, transparent, pinnable / click-through)
//  * Separate "Word timer" (page-race timer with a pages/min target) - floats on its own
//  * Settings window, everything saved in %APPDATA%\FocusX\settings.ini
//
// Build:  see build.bat   (g++ / zig c++ / cl all work)
//   g++ -O2 -std=c++17 -mwindows -static -o FocusX.exe FocusX.cpp -lws2_32 -lgdi32 -luser32 -ladvapi32
//
// Hotkeys:  Ctrl+Alt+F6  pomodoro start/pause
//           Ctrl+Alt+F7 / F8 / F9  Word timer: start-pause / +1 page / -1 page
//
// Note: run as Administrator if you want Task Manager auto-closed during locks.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <windowsx.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <time.h>
#include <math.h>
#include <string>
#include <vector>
#include <algorithm>
#include <initializer_list>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "advapi32.lib")
#endif

#define VERSION_STR L"v21.0"
#define WF(buf, ...) _snwprintf(buf, (sizeof(buf) / sizeof(wchar_t)) - 1, __VA_ARGS__)

// ------------------------------------------------------------------ palette
static const COLORREF C_BG      = RGB(18, 18, 18);
static const COLORREF C_PANEL   = RGB(26, 26, 26);
static const COLORREF C_BAR     = RGB(14, 14, 14);
static const COLORREF C_OV      = RGB(10, 10, 10);
static const COLORREF C_BLUE    = RGB(0, 229, 255);
static const COLORREF C_BLUE2   = RGB(68, 138, 255);
static const COLORREF C_BLUESFT = RGB(130, 177, 255);
static const COLORREF C_GREEN   = RGB(46, 125, 50);
static const COLORREF C_GREEN_T = RGB(0, 230, 118);
static const COLORREF C_RED     = RGB(198, 40, 40);
static const COLORREF C_RED_T   = RGB(255, 23, 68);
static const COLORREF C_MUTED   = RGB(136, 136, 136);
static const COLORREF C_GREY    = RGB(51, 51, 51);
static const COLORREF C_WHITE   = RGB(255, 255, 255);

static const wchar_t* FUNNY[] = {
    L"STEP AWAY FROM THE BOX.",
    L"YOUR KEYBOARD IS NOW A PAPERWEIGHT.",
    L"BRAIN REBOOT IN PROGRESS...",
    L"THE COMPUTER MISSES YOU, BUT I DO NOT CARE.",
    L"GO STARE AT A TREE OR SOMETHING.",
    L"ACCESS DENIED. REASON: YOU ARE TIRED.",
    L"DRINK WATER. STRETCH. BLINK.",
};

// ------------------------------------------------------------------ dpi
static int g_dpi = 96;
#define DPI(x) MulDiv((int)(x), g_dpi, 96)

// ------------------------------------------------------------------ settings
static const int UNSET = 99999;

struct Settings {
    int  workMin = 37, breakSec = 120, warnSec = 20;
    bool sleepOn = true;
    wchar_t sleepTime[8] = L"23:00";
    wchar_t wakeTime[8]  = L"04:00";
    // "let me in" last-chance period during the sleep lock
    wchar_t userName[32] = L"Nick";
    int  graceSec = 60;
    bool graceShutdown = true;
    bool useNtp = true;
    wchar_t ntpServer[64] = L"pool.ntp.org";
    double manualOffMin = 0.0;
    bool autostart = true;
    int  autostartSec = 7;
    bool sound = true, startMin = false, runAtLogin = false;
    int  blockScale = 60;
    // floating pomodoro timer
    bool floatOn = true, floatPinned = false, floatClock = true;
    int  floatScale = 100, floatOpacity = 90, floatX = UNSET, floatY = UNSET;
    // word timer
    bool wtOn = false;
    int  wtSession = 60, wtIntervalSec = 120, wtTarget = 20 /*pages/min x10, 0=off*/,
         wtOpacity = 90, wtTheme = 0, wtX = UNSET, wtY = UNSET;
    // stats
    wchar_t statDate[16] = L"";
    double statFocus = 0.0;
    int statSessions = 0;
};
static Settings g_s;
static wchar_t g_ini[MAX_PATH];

static void CopyW(wchar_t* dst, size_t n, const wchar_t* src) {
    wcsncpy(dst, src, n - 1);
    dst[n - 1] = 0;
}

static int RI(const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"s", k, d, g_ini); }
static bool RB(const wchar_t* k, bool d) { return RI(k, d ? 1 : 0) != 0; }
static void RS(const wchar_t* k, wchar_t* dst, int n) {
    wchar_t tmp[128] = {0};
    CopyW(tmp, 128, dst);
    GetPrivateProfileStringW(L"s", k, tmp, dst, n, g_ini);
}
static double RD(const wchar_t* k, double d) {
    wchar_t tmp[64] = {0}, out[64] = {0};
    WF(tmp, L"%.4f", d);
    GetPrivateProfileStringW(L"s", k, tmp, out, 64, g_ini);
    return _wtof(out);
}
static void WI(const wchar_t* k, int v) { wchar_t b[32] = {0}; WF(b, L"%d", v); WritePrivateProfileStringW(L"s", k, b, g_ini); }
static void WS_(const wchar_t* k, const wchar_t* v) { WritePrivateProfileStringW(L"s", k, v, g_ini); }
static void WD(const wchar_t* k, double v) { wchar_t b[64] = {0}; WF(b, L"%.4f", v); WritePrivateProfileStringW(L"s", k, b, g_ini); }

static void InitPaths() {
    wchar_t base[MAX_PATH] = {0};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH);
    std::wstring dir = n ? std::wstring(base) : std::wstring(L".");
    dir += L"\\FocusX";
    CreateDirectoryW(dir.c_str(), NULL);
    std::wstring f = dir + L"\\settings.ini";
    CopyW(g_ini, MAX_PATH, f.c_str());
}

static void ClampSettings() {
    g_s.workMin = std::max(1, std::min(240, g_s.workMin));
    g_s.breakSec = std::max(1, std::min(3600, g_s.breakSec));
    g_s.warnSec = std::max(0, std::min(600, g_s.warnSec));
    g_s.graceSec = std::max(10, std::min(300, g_s.graceSec));
    g_s.autostartSec = std::max(0, std::min(60, g_s.autostartSec));
    g_s.blockScale = std::max(30, std::min(120, g_s.blockScale));
    g_s.floatScale = std::max(50, std::min(300, g_s.floatScale));
    g_s.floatOpacity = std::max(20, std::min(100, g_s.floatOpacity));
    g_s.wtSession = std::max(1, std::min(600, g_s.wtSession));
    g_s.wtIntervalSec = std::max(5, std::min(3600, g_s.wtIntervalSec));
    g_s.wtTarget = std::max(0, std::min(200, g_s.wtTarget));
    g_s.wtOpacity = std::max(20, std::min(100, g_s.wtOpacity));
    g_s.wtTheme = g_s.wtTheme ? 1 : 0;
}

static void LoadSettings() {
    Settings& s = g_s;
    s.workMin = RI(L"work_min", s.workMin);
    s.breakSec = RI(L"break_sec", s.breakSec);
    s.warnSec = RI(L"warn_seconds", s.warnSec);
    s.sleepOn = RB(L"sleep_enabled", s.sleepOn);
    RS(L"sleep_time", s.sleepTime, 8);
    RS(L"wake_time", s.wakeTime, 8);
    RS(L"user_name", s.userName, 32);
    s.graceSec = RI(L"grace_sec", s.graceSec);
    s.graceShutdown = RB(L"grace_shutdown", s.graceShutdown);
    s.useNtp = RB(L"use_ntp", s.useNtp);
    RS(L"ntp_server", s.ntpServer, 64);
    s.manualOffMin = RD(L"manual_offset_min", s.manualOffMin);
    s.autostart = RB(L"autostart", s.autostart);
    s.autostartSec = RI(L"autostart_seconds", s.autostartSec);
    s.sound = RB(L"sound", s.sound);
    s.startMin = RB(L"start_minimized", s.startMin);
    s.runAtLogin = RB(L"run_at_login", s.runAtLogin);
    s.blockScale = RI(L"block_scale", s.blockScale);
    s.floatOn = RB(L"float_on", s.floatOn);
    s.floatPinned = RB(L"float_pinned", s.floatPinned);
    s.floatClock = RB(L"float_clock", s.floatClock);
    s.floatScale = RI(L"float_scale", s.floatScale);
    s.floatOpacity = RI(L"float_opacity", s.floatOpacity);
    s.floatX = RI(L"float_x", s.floatX);
    s.floatY = RI(L"float_y", s.floatY);
    s.wtOn = RB(L"wt_on", s.wtOn);
    s.wtSession = RI(L"wt_session_min", s.wtSession);
    s.wtIntervalSec = RI(L"wt_interval_sec", s.wtIntervalSec);
    s.wtTarget = RI(L"wt_target_x10", s.wtTarget);
    s.wtOpacity = RI(L"wt_opacity", s.wtOpacity);
    s.wtTheme = RI(L"wt_theme", s.wtTheme);
    s.wtX = RI(L"wt_x", s.wtX);
    s.wtY = RI(L"wt_y", s.wtY);
    RS(L"stat_date", s.statDate, 16);
    s.statFocus = RD(L"stat_focus_sec", s.statFocus);
    s.statSessions = RI(L"stat_sessions", s.statSessions);
    ClampSettings();
}

static void SaveSettings() {
    const Settings& s = g_s;
    WI(L"work_min", s.workMin);
    WI(L"break_sec", s.breakSec);
    WI(L"warn_seconds", s.warnSec);
    WI(L"sleep_enabled", s.sleepOn);
    WS_(L"sleep_time", s.sleepTime);
    WS_(L"wake_time", s.wakeTime);
    WS_(L"user_name", s.userName);
    WI(L"grace_sec", s.graceSec);
    WI(L"grace_shutdown", s.graceShutdown);
    WI(L"use_ntp", s.useNtp);
    WS_(L"ntp_server", s.ntpServer);
    WD(L"manual_offset_min", s.manualOffMin);
    WI(L"autostart", s.autostart);
    WI(L"autostart_seconds", s.autostartSec);
    WI(L"sound", s.sound);
    WI(L"start_minimized", s.startMin);
    WI(L"run_at_login", s.runAtLogin);
    WI(L"block_scale", s.blockScale);
    WI(L"float_on", s.floatOn);
    WI(L"float_pinned", s.floatPinned);
    WI(L"float_clock", s.floatClock);
    WI(L"float_scale", s.floatScale);
    WI(L"float_opacity", s.floatOpacity);
    WI(L"float_x", s.floatX);
    WI(L"float_y", s.floatY);
    WI(L"wt_on", s.wtOn);
    WI(L"wt_session_min", s.wtSession);
    WI(L"wt_interval_sec", s.wtIntervalSec);
    WI(L"wt_target_x10", s.wtTarget);
    WI(L"wt_opacity", s.wtOpacity);
    WI(L"wt_theme", s.wtTheme);
    WI(L"wt_x", s.wtX);
    WI(L"wt_y", s.wtY);
    WS_(L"stat_date", s.statDate);
    WD(L"stat_focus_sec", s.statFocus);
    WI(L"stat_sessions", s.statSessions);
}

static void SetRunAtLogin(bool on) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0,
                      KEY_SET_VALUE, &k) != ERROR_SUCCESS)
        return;
    if (on) {
        wchar_t p[MAX_PATH] = {0};
        GetModuleFileNameW(NULL, p, MAX_PATH);
        std::wstring q = L"\"" + std::wstring(p) + L"\"";
        RegSetValueExW(k, L"FocusX", 0, REG_SZ, (const BYTE*)q.c_str(), (DWORD)((q.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(k, L"FocusX");
    }
    RegCloseKey(k);
}

// ------------------------------------------------------------------ small helpers
static int ParseHHMM(const wchar_t* t) {
    int h = 0, m = 0;
    if (swscanf(t, L"%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) return h * 60 + m;
    return -1;
}

static void Fmt(double secs, wchar_t* o, size_t n) {
    int s = (int)std::max(0.0, secs);
    int h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    if (h) _snwprintf(o, n - 1, L"%d:%02d:%02d", h, m, sec);
    else   _snwprintf(o, n - 1, L"%02d:%02d", m, sec);
    o[n - 1] = 0;
}
static void FmtLong(double secs, wchar_t* o, size_t n) {
    int s = (int)std::max(0.0, secs);
    _snwprintf(o, n - 1, L"%dh %02dm", s / 3600, (s % 3600) / 60);
    o[n - 1] = 0;
}

static HFONT MakeFont(int px, int weight, const wchar_t* face) {
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static void FillSolid(HDC dc, const RECT& r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

static void DrawTxt(HDC dc, HFONT f, COLORREF c, const wchar_t* s, RECT r,
                    UINT fmt = DT_CENTER | DT_VCENTER | DT_SINGLELINE) {
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, fmt | DT_NOPREFIX);
}

static void DrawTxtAt(HDC dc, HFONT f, COLORREF c, const wchar_t* s, int cx, int cy, int w, int hh) {
    RECT r = { cx - w / 2, cy - hh, cx + w / 2, cy + hh };
    DrawTxt(dc, f, c, s, r);
}

typedef void (*PaintFn)(HDC, RECT);
static void PaintBuffered(HWND h, PaintFn fn) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(h, &ps);
    RECT rc;
    GetClientRect(h, &rc);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    fn(mem, rc);
    BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(h, &ps);
}

// ------------------------------------------------------------------ beeps
struct Note { int f, d; };
struct BeepJob { std::vector<Note> n; };
static DWORD WINAPI BeepThr(LPVOID p) {
    BeepJob* j = (BeepJob*)p;
    for (auto& n : j->n) {
        if (n.f <= 0) Sleep(n.d);
        else Beep(n.f, n.d);
    }
    delete j;
    return 0;
}
static void Play(std::initializer_list<Note> l, bool force = false) {
    if (!g_s.sound && !force) return;
    BeepJob* j = new BeepJob{ std::vector<Note>(l) };
    HANDLE t = CreateThread(NULL, 0, BeepThr, j, 0, NULL);
    if (t) CloseHandle(t);
    else delete j;
}

static void PlayVec(const std::vector<Note>& v, bool force = false) {
    if (!g_s.sound && !force) return;
    BeepJob* j = new BeepJob{ v };
    HANDLE t = CreateThread(NULL, 0, BeepThr, j, 0, NULL);
    if (t) CloseHandle(t);
    else delete j;
}

// 7 seconds of beeping (14 x 350ms beep + 150ms gap)
static void SleepWarnBeep(bool urgent) {
    std::vector<Note> v;
    for (int i = 0; i < 14; i++) {
        v.push_back({ urgent ? 1500 : 1000, 350 });
        v.push_back({ 0, 150 });
    }
    PlayVec(v, true);
}

// ------------------------------------------------------------------ time (system + NTP + manual)
static volatile LONG g_ntpOffsetMs = 0;
static volatile LONG g_ntpState = 0;  // 0 = system clock, 1 = NTP ok, 2 = unreachable
static HANDLE g_ntpWake = NULL;

static double UnixNowD() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return ((double)u.QuadPart - 116444736000000000.0) / 1e7;
}

static bool NtpQuery(const wchar_t* serverW, long* offMs) {
    char server[128] = {0};
    WideCharToMultiByte(CP_UTF8, 0, serverW, -1, server, 127, NULL, NULL);
    addrinfo hints = {}, *res = NULL;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (getaddrinfo(server, "123", &hints, &res) != 0 || !res) return false;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) { freeaddrinfo(res); return false; }
    DWORD to = 3000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&to, sizeof(to));
    unsigned char pkt[48] = {0};
    pkt[0] = 0x1b;
    bool ok = false;
    double t0 = UnixNowD();
    if (sendto(s, (const char*)pkt, 48, 0, res->ai_addr, (int)res->ai_addrlen) == 48) {
        unsigned char buf[48] = {0};
        int n = recv(s, (char*)buf, 48, 0);
        double t3 = UnixNowD();
        if (n >= 48) {
            unsigned long secs = ((unsigned long)buf[40] << 24) | (buf[41] << 16) | (buf[42] << 8) | buf[43];
            unsigned long frac = ((unsigned long)buf[44] << 24) | (buf[45] << 16) | (buf[46] << 8) | buf[47];
            double server_t = (double)secs - 2208988800.0 + (double)frac / 4294967296.0;
            double rtt = t3 - t0;
            *offMs = (long)(((server_t + rtt / 2.0) - t3) * 1000.0);
            ok = true;
        }
    }
    closesocket(s);
    freeaddrinfo(res);
    return ok;
}

static DWORD WINAPI NtpThread(LPVOID) {
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    for (;;) {
        DWORD wait = 5000;
        if (g_s.useNtp) {
            wchar_t srv[64];
            CopyW(srv, 64, g_s.ntpServer[0] ? g_s.ntpServer : L"pool.ntp.org");
            long off = 0;
            if (NtpQuery(srv, &off)) {
                g_ntpOffsetMs = off;
                g_ntpState = 1;
                wait = 1800000;
            } else {
                g_ntpState = 2;
                wait = 60000;
            }
        } else {
            g_ntpOffsetMs = 0;
            g_ntpState = 0;
        }
        WaitForSingleObject(g_ntpWake, wait);
    }
    return 0;
}

static time_t NowEpoch() {
    return (time_t)floor(UnixNowD() + g_ntpOffsetMs / 1000.0 + g_s.manualOffMin * 60.0);
}
static tm NowTm() {
    time_t e = NowEpoch();
    tm t = {};
    localtime_s(&t, &e);
    return t;
}
static int SecsUntil(const wchar_t* hhmm, const tm& n) {
    int m = ParseHHMM(hhmm);
    if (m < 0) m = 0;
    int cur = n.tm_hour * 3600 + n.tm_min * 60 + n.tm_sec;
    int d = m * 60 - cur;
    if (d <= 0) d += 86400;
    return d;
}
static bool InSleepWindow(const tm& n) {
    if (!g_s.sleepOn) return false;
    int st = ParseHHMM(g_s.sleepTime), wk = ParseHHMM(g_s.wakeTime);
    if (st < 0 || wk < 0 || st == wk) return false;
    int t = n.tm_hour * 60 + n.tm_min;
    if (st > wk) return t >= st || t < wk;
    return st <= t && t < wk;
}

// ------------------------------------------------------------------ pomodoro state
enum State { S_IDLE, S_FOCUS, S_BREAK, S_SLEEP };
static State g_state = S_IDLE;
static bool g_paused = false;
static double g_remaining = 0, g_phaseTotal = 1;
static ULONGLONG g_deadline = 0, g_lastTick = 0, g_lastSave = 0, g_autoDeadline = 0;
static int g_sessionsDone = 0;
static int g_warnedMask = 0;
static int g_sleepWarned = 0;  // bit0 = 5 min warning given, bit1 = 2 min warning given
static bool g_grace = false, g_graceUsed = false;
static ULONGLONG g_graceDeadline = 0;
static int g_graceLastBeep = -1;
static time_t g_sleepStart = 0;
static const wchar_t* g_breakText = L"";

static HWND g_main = NULL, g_float = NULL, g_overlay = NULL, g_wtWnd = NULL, g_setWnd = NULL, g_bnWnd = NULL;

static COLORREF StateColor() {
    switch (g_state) {
    case S_BREAK: return C_RED_T;
    case S_SLEEP: return C_BLUE2;
    default: return C_BLUE;
    }
}

// forward declarations
static void ApplyFloat();
static void ApplyWord();
static void ShowSettings();
static void ShowOverlay();
static void HideOverlay();
static void BlockInputs();
static void Unblock();
static void OnMain();
static void StartFocus();

// ------------------------------------------------------------------ blocking (low-level hooks)
static HHOOK g_kbHook = NULL, g_msHook = NULL;
static bool g_blocked = false;

static std::string g_typed;  // last letters typed while locked (to spot "let me in")

static LRESULT CALLBACK KbProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) {
        // every key is swallowed, but during the sleep lock we listen for the phrase "let me in"
        if ((w == WM_KEYDOWN || w == WM_SYSKEYDOWN) && g_state == S_SLEEP && !g_grace && !g_graceUsed) {
            DWORD vk = ((KBDLLHOOKSTRUCT*)l)->vkCode;
            if (vk >= 'A' && vk <= 'Z') {
                g_typed += (char)(vk - 'A' + 'a');
                if (g_typed.size() > 7) g_typed.erase(0, g_typed.size() - 7);
                if (g_typed == "letmein") {
                    g_typed.clear();
                    PostMessageW(g_main, WM_APP + 1, 0, 0);
                }
            } else if (vk == VK_BACK && !g_typed.empty()) {
                g_typed.pop_back();
            }
        }
        return 1;
    }
    return CallNextHookEx(NULL, code, w, l);
}
static LRESULT CALLBACK MsProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) return 1;
    return CallNextHookEx(NULL, code, w, l);
}

static void BlockInputs() {
    if (g_blocked) return;
    g_blocked = true;
    HINSTANCE hi = GetModuleHandleW(NULL);
    g_kbHook = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, hi, 0);
    g_msHook = SetWindowsHookExW(WH_MOUSE_LL, MsProc, hi, 0);
    SetTimer(g_main, 3, 500, NULL);  // task manager killer
}
static void Unblock() {
    g_blocked = false;
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = NULL; }
    if (g_msHook) { UnhookWindowsHookEx(g_msHook); g_msHook = NULL; }
    if (g_main) KillTimer(g_main, 3);
}
// releases keyboard + mouse but leaves the Task Manager killer running
static void UnhookInputs() {
    g_blocked = false;
    if (g_kbHook) { UnhookWindowsHookEx(g_kbHook); g_kbHook = NULL; }
    if (g_msHook) { UnhookWindowsHookEx(g_msHook); g_msHook = NULL; }
}
static void KillTaskMgr() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"taskmgr.exe") == 0) {
                HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (p) { TerminateProcess(p, 0); CloseHandle(p); }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

// ------------------------------------------------------------------ block screen overlay
static HFONT g_ovTag = NULL, g_ovTitle = NULL, g_ovTimer = NULL, g_ovClock = NULL;

static void PaintOverlay(HDC dc, RECT rc) {
    FillSolid(dc, rc, C_OV);
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN);
    int ox = -vx, oy = -vy;  // primary monitor origin in window coords
    int cx = ox + W / 2, cy = oy + (int)(H * 0.46);
    tm now = NowTm();

    wchar_t tag[96] = {0}, tmr[32] = {0}, clk[32] = {0};
    const wchar_t* title = L"";
    COLORREF col;
    double frac = 0;
    if (g_state == S_BREAK) {
        col = g_remaining <= 10 ? C_GREEN_T : C_RED_T;  // green = almost free
        frac = 1.0 - g_remaining / std::max(1.0, g_phaseTotal);
        CopyW(tag, 96, L"MANDATORY BREAK");
        title = g_breakText;
        Fmt(g_remaining, tmr, 32);
    } else if (g_state == S_SLEEP) {
        col = C_BLUE2;
        int left = SecsUntil(g_s.wakeTime, now);
        double elapsed = (double)(NowEpoch() - g_sleepStart);
        frac = elapsed / std::max(1.0, elapsed + left);
        WF(tag, L"SLEEP MODE  -  UNLOCKS AT %ls", g_s.wakeTime);
        title = L"GO TO SLEEP.";
        Fmt(left, tmr, 32);
    } else {
        return;
    }
    WF(clk, L"%02d:%02d:%02d", now.tm_hour, now.tm_min, now.tm_sec);

    int hh = H / 14;
    DrawTxtAt(dc, g_ovTag, col, tag, cx, cy - (int)(H * 0.10), W, hh);
    DrawTxtAt(dc, g_ovTitle, C_WHITE, title, cx, cy - (int)(H * 0.04), W, hh);
    DrawTxtAt(dc, g_ovTimer, col, tmr, cx, cy + (int)(H * 0.05), W, hh);
    int bw = (int)(W * 0.26), by = cy + (int)(H * 0.13), bh = DPI(6);
    RECT bg = { cx - bw / 2, by, cx + bw / 2, by + bh };
    FillSolid(dc, bg, RGB(38, 38, 38));
    RECT fg = { bg.left, by, bg.left + (int)(bw * std::max(0.0, std::min(1.0, frac))), by + bh };
    FillSolid(dc, fg, col);
    if (g_state == S_SLEEP && !g_graceUsed) {
        wchar_t hint[200] = {0};
        if (g_s.graceShutdown)
            WF(hint, L"Unsaved work? Type  let me in  -  you get %d sec to save, then the PC shuts down.", g_s.graceSec);
        else
            WF(hint, L"Unsaved work? Type  let me in  -  you get %d sec to save, then the lock returns.", g_s.graceSec);
        DrawTxtAt(dc, g_ovClock, RGB(110, 110, 110), hint, cx, by + (int)(H * 0.08), W, hh / 2);
    }
    DrawTxtAt(dc, g_ovClock, RGB(138, 138, 138), clk, cx, oy + (int)(H * 0.93), W, hh / 2);
}

static LRESULT CALLBACK OverlayProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintBuffered(h, PaintOverlay); return 0;
    case WM_SETCURSOR: SetCursor(NULL); return TRUE;
    case WM_SYSCOMMAND:
        if ((w & 0xFFF0) == SC_CLOSE) return 0;
        break;
    }
    return DefWindowProcW(h, m, w, l);
}

static void ShowOverlay() {
    HideOverlay();
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    int H = GetSystemMetrics(SM_CYSCREEN);
    double sc = std::max(0.3, g_s.blockScale / 100.0);
    auto px = [&](double div) { return std::max(10, (int)(H / div * sc)); };
    g_ovTag = MakeFont(px(40), FW_BOLD, L"Segoe UI");
    g_ovTitle = MakeFont(px(24), FW_BOLD, L"Segoe UI");
    g_ovTimer = MakeFont(px(12), FW_BOLD, L"Verdana");
    g_ovClock = MakeFont(px(30), FW_NORMAL, L"Segoe UI");
    g_overlay = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"FocusXOverlay", L"FocusX Lock", WS_POPUP,
                                vx, vy, vw, vh, NULL, NULL, GetModuleHandleW(NULL), NULL);
    ShowWindow(g_overlay, SW_SHOW);
    SetForegroundWindow(g_overlay);
    InvalidateRect(g_overlay, NULL, FALSE);
}

static void HideOverlay() {
    if (g_overlay) { DestroyWindow(g_overlay); g_overlay = NULL; }
    HFONT* fs[] = { &g_ovTag, &g_ovTitle, &g_ovTimer, &g_ovClock };
    for (HFONT* f : fs) if (*f) { DeleteObject(*f); *f = NULL; }
}

// ------------------------------------------------------------------ "let me in": last-chance grace, then shutdown
static HFONT g_bnF1 = NULL, g_bnF2 = NULL, g_bnF3 = NULL;

static double GraceLeft() {
    return std::max(0.0, ((double)g_graceDeadline - (double)GetTickCount64()) / 1000.0);
}

static void PaintBanner(HDC dc, RECT rc) {
    FillSolid(dc, rc, RGB(120, 12, 20));
    int W = rc.right, H = rc.bottom;
    double left = GraceLeft();
    // progress bar (drains)
    int bh = std::max(4, H / 28);
    RECT bg = { 0, 0, W, bh };
    FillSolid(dc, bg, RGB(70, 8, 12));
    RECT fg = { 0, 0, (int)(W * std::min(1.0, left / std::max(1, g_s.graceSec))), bh };
    FillSolid(dc, fg, C_WHITE);

    wchar_t name[32] = {0}, l1[128] = {0}, tmr[32] = {0}, l3[160] = {0};
    CopyW(name, 32, g_s.userName[0] ? g_s.userName : L"you");
    _wcsupr(name);
    WF(l1, L"%ls, YOU TYPED \"LET ME IN\".", name);
    Fmt(left, tmr, 32);
    if (g_s.graceShutdown) CopyW(l3, 160, L"SAVE YOUR WORK NOW. THE PC SHUTS DOWN WHEN THIS HITS 00:00.");
    else CopyW(l3, 160, L"SAVE YOUR WORK NOW. THE LOCK COMES BACK WHEN THIS HITS 00:00.");
    DrawTxtAt(dc, g_bnF1, C_WHITE, l1, W / 2, (int)(H * 0.20), W, H / 7);
    DrawTxtAt(dc, g_bnF3, C_WHITE, tmr, W / 2, (int)(H * 0.52), W, H / 4);
    DrawTxtAt(dc, g_bnF2, RGB(255, 200, 200), l3, W / 2, (int)(H * 0.87), W, H / 8);
}

static LRESULT CALLBACK GraceProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintBuffered(h, PaintBanner); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_CLOSE: return 0;  // cannot be closed
    case WM_SYSCOMMAND:
        if ((w & 0xFFF0) == SC_CLOSE) return 0;
        break;
    }
    return DefWindowProcW(h, m, w, l);
}

static void ShowBanner() {
    if (g_bnWnd) return;
    g_bnF1 = MakeFont(DPI(22), FW_BOLD, L"Segoe UI");
    g_bnF2 = MakeFont(DPI(15), FW_BOLD, L"Segoe UI");
    g_bnF3 = MakeFont(DPI(58), FW_BOLD, L"Consolas");
    int W = GetSystemMetrics(SM_CXSCREEN), H = DPI(180);
    g_bnWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"FocusXGrace", L"FocusX",
                              WS_POPUP, 0, 0, W, H, NULL, NULL, GetModuleHandleW(NULL), NULL);
    ShowWindow(g_bnWnd, SW_SHOWNOACTIVATE);
}

static void HideBanner() {
    if (g_bnWnd) { DestroyWindow(g_bnWnd); g_bnWnd = NULL; }
    HFONT* fs[] = { &g_bnF1, &g_bnF2, &g_bnF3 };
    for (HFONT* f : fs) if (*f) { DeleteObject(*f); *f = NULL; }
}

static bool ShutdownPC() {
    HANDLE tok;
    TOKEN_PRIVILEGES tp = {};
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        LookupPrivilegeValueW(NULL, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid);
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(tok, FALSE, &tp, 0, NULL, NULL);
        CloseHandle(tok);
    }
    return ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE, 0) != 0;
}

static void StartGrace() {
    if (g_state != S_SLEEP || g_grace || g_graceUsed) return;
    g_grace = true;
    g_graceUsed = true;  // one "let me in" per night
    g_graceLastBeep = -1;
    g_typed.clear();
    g_graceDeadline = GetTickCount64() + (ULONGLONG)g_s.graceSec * 1000ULL;
    HideOverlay();
    UnhookInputs();  // keyboard + mouse work again so you can save; Task Manager stays blocked
    ShowBanner();
    Play({ {1200, 200}, {0, 100}, {1200, 200}, {0, 100}, {1200, 200} }, true);
}

static void EndGrace() {
    HideBanner();
    g_grace = false;
    if (g_s.graceShutdown) {
        SaveSettings();
        if (ShutdownPC()) return;
    }
    // shutdown disabled (or refused): the lock comes straight back
    ShowOverlay();
    BlockInputs();
}

// ------------------------------------------------------------------ pomodoro logic
static void RolloverStats(const tm& now) {
    wchar_t d[16] = {0};
    WF(d, L"%04d-%02d-%02d", now.tm_year + 1900, now.tm_mon + 1, now.tm_mday);
    if (wcscmp(g_s.statDate, d) != 0) {
        CopyW(g_s.statDate, 16, d);
        g_s.statFocus = 0;
        g_s.statSessions = 0;
    }
}

static void StartFocus() {
    HideOverlay();
    Unblock();
    g_state = S_FOCUS;
    g_paused = false;
    g_phaseTotal = std::max(1, g_s.workMin) * 60.0;
    g_remaining = g_phaseTotal;
    g_deadline = GetTickCount64() + (ULONGLONG)(g_phaseTotal * 1000);
    g_warnedMask = 0;
    Play({ {800, 150}, {1000, 150} });
}

static void FinishFocus() {
    g_s.statSessions++;
    g_sessionsDone++;
    SaveSettings();
    g_state = S_BREAK;
    g_paused = false;
    g_phaseTotal = (double)std::max(1, g_s.breakSec);
    g_remaining = g_phaseTotal;
    g_deadline = GetTickCount64() + (ULONGLONG)(g_phaseTotal * 1000);
    g_breakText = FUNNY[rand() % (sizeof(FUNNY) / sizeof(FUNNY[0]))];
    if (g_setWnd) DestroyWindow(g_setWnd);
    ShowOverlay();
    BlockInputs();
    Play({ {600, 300}, {500, 300} });
}

static void EnterSleep() {
    g_state = S_SLEEP;
    g_paused = false;
    g_grace = false;
    g_graceUsed = false;
    g_typed.clear();
    g_sleepStart = NowEpoch();
    if (g_setWnd) DestroyWindow(g_setWnd);
    ShowOverlay();
    BlockInputs();
    Play({ {500, 400}, {400, 400}, {300, 600} });
}

static void ExitSleep() {
    HideBanner();
    g_grace = false;
    g_graceUsed = false;
    HideOverlay();
    Unblock();
    g_sleepWarned = 0;
    g_state = S_IDLE;
    StartFocus();
}

static void CheckBreakWarning() {
    int w = g_s.warnSec;
    if (w <= 0 || g_remaining <= 0) return;
    int marks[2] = { w, w > 10 ? 10 : 0 };
    for (int i = 0; i < 2; i++) {
        int m = marks[i];
        if (m > 0 && g_remaining <= m && !(g_warnedMask & (1 << i))) {
            g_warnedMask |= (1 << i);
            Play({ {1000, 120}, {0, 80}, {1000, 120}, {0, 80}, {1000, 120} }, true);
            break;
        }
    }
}

static void OnMain() {
    if (g_state == S_IDLE) {
        g_autoDeadline = 0;
        StartFocus();
    } else if (g_state == S_FOCUS) {
        if (g_paused) {
            g_deadline = GetTickCount64() + (ULONGLONG)(g_remaining * 1000);
            g_paused = false;
        } else {
            g_paused = true;
        }
    }
}

static void ResetPomo() {
    if (g_state == S_BREAK || g_state == S_SLEEP) return;
    g_autoDeadline = 0;
    g_state = S_IDLE;
    g_paused = false;
    g_remaining = 0;
    g_sessionsDone = 0;
}

static void Logic() {
    ULONGLONG mono = GetTickCount64();
    double dtm = std::min((double)(mono - g_lastTick) / 1000.0, 2.0);
    g_lastTick = mono;
    tm now = NowTm();
    RolloverStats(now);

    bool inSleep = InSleepWindow(now);
    if (inSleep && g_state != S_SLEEP) EnterSleep();
    else if (g_state == S_SLEEP && !inSleep) ExitSleep();

    // "let me in" countdown: last 10 seconds tick, then shutdown (or relock)
    if (g_grace) {
        double gl = GraceLeft();
        int gs = (int)ceil(gl);
        if (gs <= 10 && gs > 0 && gs != g_graceLastBeep) {
            g_graceLastBeep = gs;
            Play({ {1500, 60} }, true);
        }
        if (gl <= 0) EndGrace();
    }

    // two warnings before the sleep lock: 5 min and 2 min, each a 7-second beep
    if (g_s.sleepOn && g_state != S_SLEEP) {
        int left = SecsUntil(g_s.sleepTime, now);
        if (left <= 120) {
            if (!(g_sleepWarned & 2)) {
                g_sleepWarned |= 3;
                SleepWarnBeep(true);
            }
        } else if (left <= 300) {
            if (!(g_sleepWarned & 1)) {
                g_sleepWarned |= 1;
                SleepWarnBeep(false);
            }
        } else {
            g_sleepWarned = 0;
        }
    }

    if (g_state == S_IDLE) {
        if (g_autoDeadline && mono >= g_autoDeadline) {
            g_autoDeadline = 0;
            StartFocus();
        }
    } else if ((g_state == S_FOCUS || g_state == S_BREAK) && !g_paused) {
        g_remaining = ((double)g_deadline - (double)mono) / 1000.0;
        if (g_state == S_FOCUS) {
            g_s.statFocus += dtm;
            CheckBreakWarning();
        }
        if (g_remaining <= 0) {
            if (g_state == S_FOCUS) FinishFocus();
            else StartFocus();
        }
    }

    if (mono - g_lastSave > 60000) {
        g_lastSave = mono;
        SaveSettings();
    }
}

// ------------------------------------------------------------------ floating pomodoro timer
static HFONT g_ffLab = NULL, g_ffTime = NULL, g_ffClk = NULL;

static void FloatTexts(wchar_t* label, wchar_t* tmr, COLORREF* tcol, double* frac, const tm& now) {
    *tcol = C_WHITE;
    *frac = 0;
    switch (g_state) {
    case S_IDLE:
        CopyW(label, 32, L"STANDBY");
        WF(tmr, L"%02d:00", g_s.workMin);
        *tcol = RGB(120, 120, 120);
        break;
    case S_FOCUS:
        CopyW(label, 32, g_paused ? L"PAUSED" : L"FOCUS");
        Fmt(g_remaining, tmr, 32);
        *frac = g_remaining / std::max(1.0, g_phaseTotal);
        if (!g_paused && g_s.warnSec > 0 && g_remaining <= g_s.warnSec) *tcol = C_RED_T;
        break;
    case S_BREAK:
        CopyW(label, 32, L"BREAK");
        Fmt(g_remaining, tmr, 32);
        *frac = g_remaining / std::max(1.0, g_phaseTotal);
        *tcol = C_RED_T;
        break;
    case S_SLEEP:
        CopyW(label, 32, L"SLEEP");
        Fmt(SecsUntil(g_s.wakeTime, now), tmr, 32);
        *frac = 1.0;
        *tcol = C_BLUE2;
        break;
    }
}

static void PaintFloat(HDC dc, RECT rc) {
    FillSolid(dc, rc, C_BG);
    tm now = NowTm();
    wchar_t label[32] = {0}, tmr[32] = {0}, clk[64] = {0};
    COLORREF tcol;
    double frac;
    FloatTexts(label, tmr, &tcol, &frac, now);
    COLORREF acc = StateColor();
    int W = rc.right, H = rc.bottom;

    // progress bar along the top
    int bh = std::max(3, H / 28);
    RECT bg = { 0, 0, W, bh };
    FillSolid(dc, bg, RGB(38, 38, 38));
    RECT fg = { 0, 0, (int)(W * std::max(0.0, std::min(1.0, frac))), bh };
    FillSolid(dc, fg, acc);

    bool ck = g_s.floatClock;
    int y1 = (int)(H * (ck ? 0.22 : 0.25)), y2 = (int)(H * (ck ? 0.56 : 0.66)), y3 = (int)(H * 0.88);
    DrawTxtAt(dc, g_ffLab, acc, label, W / 2, y1, W, H / 8);
    DrawTxtAt(dc, g_ffTime, tcol, tmr, W / 2, y2, W, H / 4);
    if (ck) {
        wchar_t d[40] = {0};
        wcsftime(d, 39, L"%a %d %b", &now);
        WF(clk, L"%02d:%02d:%02d  |  %ls", now.tm_hour, now.tm_min, now.tm_sec, d);
        DrawTxtAt(dc, g_ffClk, RGB(160, 160, 160), clk, W / 2, y3, W, H / 8);
    }
}

enum { F_TOGGLE = 5001, F_PIN, F_BIGGER, F_SMALLER, F_CLOCK, F_SHOWMAIN, F_HIDE, F_OP = 5100 };

static void FloatMenu(HWND h, int x, int y) {
    HMENU m = CreatePopupMenu(), op = CreatePopupMenu();
    const int oo[] = { 100, 90, 75, 50, 35 };
    wchar_t b[32];
    for (int a : oo) {
        WF(b, L"%d%%", a);
        AppendMenuW(op, MF_STRING | (a == g_s.floatOpacity ? MF_CHECKED : 0), F_OP + a, b);
    }
    const wchar_t* t = g_state == S_IDLE ? L"Start\tCtrl+Alt+F6"
                     : (g_paused ? L"Continue\tCtrl+Alt+F6" : L"Pause\tCtrl+Alt+F6");
    AppendMenuW(m, MF_STRING, F_TOGGLE, t);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, F_PIN, L"Pin here (click-through)");
    AppendMenuW(m, MF_STRING, F_BIGGER, L"Bigger");
    AppendMenuW(m, MF_STRING, F_SMALLER, L"Smaller");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)op, L"Opacity");
    AppendMenuW(m, MF_STRING | (g_s.floatClock ? MF_CHECKED : 0), F_CLOCK, L"Show wall clock line");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, F_SHOWMAIN, L"Open FocusX window");
    AppendMenuW(m, MF_STRING, F_HIDE, L"Hide this timer");
    SetForegroundWindow(h);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, x, y, 0, h, NULL);
    PostMessageW(h, WM_NULL, 0, 0);
    DestroyMenu(m);
}

static LRESULT CALLBACK FloatProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintBuffered(h, PaintFloat); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return g_s.floatPinned ? HTTRANSPARENT : HTCAPTION;
    case WM_NCLBUTTONDBLCLK: OnMain(); return 0;
    case WM_NCRBUTTONUP: FloatMenu(h, GET_X_LPARAM(l), GET_Y_LPARAM(l)); return 0;
    case WM_EXITSIZEMOVE: {
        RECT r;
        GetWindowRect(h, &r);
        g_s.floatX = r.left;
        g_s.floatY = r.top;
        SaveSettings();
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id == F_TOGGLE) OnMain();
        else if (id == F_PIN) { g_s.floatPinned = true; ApplyFloat(); }
        else if (id == F_BIGGER) { g_s.floatScale = std::min(300, g_s.floatScale + 20); ApplyFloat(); }
        else if (id == F_SMALLER) { g_s.floatScale = std::max(50, g_s.floatScale - 20); ApplyFloat(); }
        else if (id == F_CLOCK) { g_s.floatClock = !g_s.floatClock; ApplyFloat(); }
        else if (id == F_SHOWMAIN) { ShowWindow(g_main, SW_RESTORE); SetForegroundWindow(g_main); }
        else if (id == F_HIDE) { g_s.floatOn = false; ApplyFloat(); }
        else if (id > F_OP && id <= F_OP + 100) { g_s.floatOpacity = id - F_OP; ApplyFloat(); }
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

static bool PosVisible(int x, int y, int W) {
    int vx = GetSystemMetrics(SM_XVIRTUALSCREEN), vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN), vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    return x != UNSET && y != UNSET && x > vx - W + 50 && x < vx + vw - 50 && y >= vy - 10 && y < vy + vh - 50;
}

static void ApplyFloat() {
    if (!g_s.floatOn) {
        if (g_float) ShowWindow(g_float, SW_HIDE);
        return;
    }
    double sc = g_s.floatScale / 100.0;
    int W = (int)(DPI(250) * sc), H = (int)(DPI(g_s.floatClock ? 108 : 84) * sc);
    if (!g_float) {
        g_float = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
                                  L"FocusXFloat", L"FocusX Timer", WS_POPUP, 0, 0, W, H, NULL, NULL,
                                  GetModuleHandleW(NULL), NULL);
    }
    HFONT* fs[] = { &g_ffLab, &g_ffTime, &g_ffClk };
    for (HFONT* f : fs) if (*f) { DeleteObject(*f); *f = NULL; }
    g_ffLab = MakeFont((int)(DPI(15) * sc), FW_BOLD, L"Segoe UI");
    g_ffTime = MakeFont((int)(DPI(44) * sc), FW_BOLD, L"Consolas");
    g_ffClk = MakeFont((int)(DPI(13) * sc), FW_NORMAL, L"Segoe UI");

    int x = g_s.floatX, y = g_s.floatY;
    if (!PosVisible(x, y, W)) {
        x = GetSystemMetrics(SM_CXSCREEN) - W - DPI(40);
        y = DPI(60);
        g_s.floatX = x;
        g_s.floatY = y;
    }
    SetWindowPos(g_float, HWND_TOPMOST, x, y, W, H, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetWindowRgn(g_float, CreateRoundRectRgn(0, 0, W + 1, H + 1, DPI(18), DPI(18)), TRUE);
    SetLayeredWindowAttributes(g_float, 0, (BYTE)(g_s.floatOpacity * 255 / 100), LWA_ALPHA);
    LONG_PTR ex = GetWindowLongPtrW(g_float, GWL_EXSTYLE);
    ex = g_s.floatPinned ? (ex | WS_EX_TRANSPARENT) : (ex & ~(LONG_PTR)WS_EX_TRANSPARENT);
    SetWindowLongPtrW(g_float, GWL_EXSTYLE, ex);
    InvalidateRect(g_float, NULL, FALSE);
}

// ------------------------------------------------------------------ WORD TIMER (separate floating feature)
struct WTheme { COLORREF bg, fg, dim, accent, flash, good, bad; };
static const WTheme WT[2] = {
    { RGB(24, 24, 30),    RGB(240, 240, 240), RGB(150, 150, 165), RGB(255, 170, 60), RGB(190, 55, 55),
      RGB(30, 110, 50),   RGB(190, 55, 55) },
    { RGB(250, 244, 230), RGB(40, 36, 30),    RGB(130, 120, 105), RGB(200, 110, 20), RGB(240, 170, 90),
      RGB(150, 210, 140), RGB(240, 150, 130) },
};
enum { W_TOGGLE = 6001, W_ADD, W_SUB, W_RESET, W_THEME, W_MAIN, W_CLOSE,
       W_SESS = 7000, W_IV = 8000, W_TGT = 9000, W_OP = 10000 };
#define HK_POMO  1
#define HK_WTOG  11
#define HK_WADD  12
#define HK_WSUB  13

static bool g_wtRunning = false, g_wtDone = false, g_wtLapOk = false;
static ULONGLONG g_wtElapsed = 0, g_wtIvElapsed = 0, g_wtLast = 0, g_wtFlashUntil = 0;
static int g_wtPages = 0, g_wtPagesAtLap = 0, g_wtLastLap = -1;
static HFONT g_wBig = NULL, g_wMid = NULL, g_wSmall = NULL, g_wTiny = NULL;

static void WtReset() {
    g_wtRunning = false;
    g_wtDone = false;
    g_wtElapsed = g_wtIvElapsed = 0;
    g_wtPages = g_wtPagesAtLap = 0;
    g_wtLastLap = -1;
    g_wtFlashUntil = 0;
}
static void WtToggle() {
    if (g_wtDone) WtReset();
    g_wtRunning = !g_wtRunning;
    g_wtLast = GetTickCount64();
}
static void WtAdd(int d) {
    g_wtPages = std::max(0, g_wtPages + d);
}

static void WtTick() {
    ULONGLONG now = GetTickCount64();
    if (g_wtRunning) {
        ULONGLONG d = now - g_wtLast;
        g_wtElapsed += d;
        g_wtIvElapsed += d;
        ULONGLONG sess = (ULONGLONG)g_s.wtSession * 60000ULL;
        ULONGLONG iv = (ULONGLONG)g_s.wtIntervalSec * 1000ULL;
        if (g_wtElapsed >= sess) {
            g_wtElapsed = sess;
            g_wtRunning = false;
            g_wtDone = true;
            Play({ {784, 200}, {988, 200}, {1319, 450} }, true);
        } else if (iv > 0 && g_wtIvElapsed >= iv) {
            g_wtIvElapsed %= iv;
            g_wtLastLap = g_wtPages - g_wtPagesAtLap;
            g_wtPagesAtLap = g_wtPages;
            g_wtFlashUntil = now + 4000;
            if (g_s.wtTarget > 0) {
                // lap pages >= target/10 * seconds/60
                g_wtLapOk = (long long)g_wtLastLap * 600 >= (long long)g_s.wtTarget * g_s.wtIntervalSec;
                if (g_wtLapOk) Play({ {880, 140}, {1175, 220} }, true);
                else           Play({ {500, 200}, {380, 320} }, true);
            } else {
                Play({ {880, 140}, {1175, 220} }, true);
            }
        }
    }
    g_wtLast = now;
    if (g_wtWnd) InvalidateRect(g_wtWnd, NULL, FALSE);
}

static void PaintWord(HDC dc, RECT rc) {
    const WTheme& t = WT[g_s.wtTheme];
    ULONGLONG now = GetTickCount64();
    bool flashing = now < g_wtFlashUntil;
    COLORREF bgc = t.bg;
    if (g_wtDone) bgc = t.flash;
    else if (flashing) bgc = g_s.wtTarget > 0 ? (g_wtLapOk ? t.good : t.bad) : t.flash;
    FillSolid(dc, rc, bgc);
    int W = rc.right;

    ULONGLONG sess = (ULONGLONG)g_s.wtSession * 60000ULL;
    ULONGLONG el = std::min(g_wtElapsed, sess);
    RECT pb = { 0, 0, (LONG)((ULONGLONG)W * el / sess), DPI(5) };
    FillSolid(dc, pb, t.accent);

    wchar_t tm_[32] = {0};
    ULONGLONG left = (sess - el + 999) / 1000;
    Fmt((double)left, tm_, 32);
    RECT r1 = { 0, DPI(10), W, DPI(76) };
    DrawTxt(dc, g_wBig, t.fg, tm_, r1);

    wchar_t l2[96] = {0};
    COLORREF c2 = t.dim;
    ULONGLONG iv = (ULONGLONG)g_s.wtIntervalSec * 1000ULL;
    if (g_wtDone) { CopyW(l2, 96, L"TIME'S UP!"); c2 = t.fg; }
    else if (flashing) {
        if (g_s.wtTarget > 0) CopyW(l2, 96, g_wtLapOk ? L"ON PACE - KEEP GOING!" : L"BEHIND PACE - FASTER!");
        else CopyW(l2, 96, L"HOW MANY PAGES?!");
        c2 = t.fg;
    }
    else if (!g_wtRunning && g_wtElapsed == 0) CopyW(l2, 96, L"double-click to start");
    else {
        ULONGLONG nl = (iv - g_wtIvElapsed + 999) / 1000;
        WF(l2, L"%lsnext check %02d:%02d", g_wtRunning ? L"" : L"paused | ", (int)(nl / 60), (int)(nl % 60));
    }
    RECT r2 = { 0, DPI(76), W, DPI(98) };
    DrawTxt(dc, g_wMid, c2, l2, r2);

    double em = (double)g_wtElapsed / 60000.0;
    double pace = em > 0.1 ? g_wtPages / em : 0.0;
    wchar_t l3[128] = {0};
    WF(l3, L"%d pages | %.1f/min", g_wtPages, pace);
    if (g_wtLastLap >= 0) {
        wchar_t t2[32] = {0};
        WF(t2, L" | last +%d", g_wtLastLap);
        wcsncat(l3, t2, 127 - wcslen(l3));
    }
    RECT r3 = { 0, DPI(100), W, DPI(122) };
    DrawTxt(dc, g_wSmall, t.fg, l3, r3);

    wchar_t l4[128] = {0};
    if (g_s.wtTarget > 0 && (g_wtRunning || g_wtElapsed > 0)) {
        int need = (int)ceil(g_s.wtTarget * g_s.wtIntervalSec / 600.0);
        WF(l4, L"this lap %d/%d pages  (goal %.1f/min)", g_wtPages - g_wtPagesAtLap, need, g_s.wtTarget / 10.0);
    } else {
        CopyW(l4, 128, L"Ctrl+Alt+F7 go | F8/F9 pages | right-click menu");
    }
    RECT r4 = { 0, DPI(126), W, DPI(146) };
    DrawTxt(dc, g_wTiny, t.dim, l4, r4);
}

static void WtMenu(HWND h, int x, int y) {
    HMENU m = CreatePopupMenu(), s = CreatePopupMenu(), iv = CreatePopupMenu(), tg = CreatePopupMenu(),
          op = CreatePopupMenu();
    wchar_t b[64];
    const int ss[] = { 15, 25, 45, 60, 90, 120, 180 };
    for (int a : ss) { WF(b, L"%d min", a); AppendMenuW(s, MF_STRING | (a == g_s.wtSession ? MF_CHECKED : 0), W_SESS + a, b); }
    const int ii[] = { 15, 30, 60, 120, 180, 300, 600 };
    for (int a : ii) {
        if (a < 60) WF(b, L"every %d sec", a); else WF(b, L"every %d min", a / 60);
        AppendMenuW(iv, MF_STRING | (a == g_s.wtIntervalSec ? MF_CHECKED : 0), W_IV + a, b);
    }
    AppendMenuW(tg, MF_STRING | (g_s.wtTarget == 0 ? MF_CHECKED : 0), W_TGT, L"Off");
    const int tt[] = { 5, 10, 15, 20, 30, 50, 100 };
    for (int a : tt) { WF(b, L"%.1f pages/min", a / 10.0); AppendMenuW(tg, MF_STRING | (a == g_s.wtTarget ? MF_CHECKED : 0), W_TGT + a, b); }
    const int oo[] = { 100, 85, 70, 50, 35 };
    for (int a : oo) { WF(b, L"%d%%", a); AppendMenuW(op, MF_STRING | (a == g_s.wtOpacity ? MF_CHECKED : 0), W_OP + a, b); }

    AppendMenuW(m, MF_STRING, W_TOGGLE, g_wtRunning ? L"Pause\tCtrl+Alt+F7" : L"Start\tCtrl+Alt+F7");
    AppendMenuW(m, MF_STRING, W_ADD, L"+1 page\tCtrl+Alt+F8");
    AppendMenuW(m, MF_STRING, W_SUB, L"-1 page\tCtrl+Alt+F9");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)s, L"Session length");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)iv, L"Beep interval");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)tg, L"Pace goal (pages/min)");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)op, L"Opacity");
    AppendMenuW(m, MF_STRING, W_THEME, L"Switch dark / cream");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING, W_RESET, L"Reset everything");
    AppendMenuW(m, MF_STRING, W_MAIN, L"Open FocusX window");
    AppendMenuW(m, MF_STRING, W_CLOSE, L"Close Word timer");
    SetForegroundWindow(h);
    TrackPopupMenu(m, TPM_RIGHTBUTTON, x, y, 0, h, NULL);
    PostMessageW(h, WM_NULL, 0, 0);
    DestroyMenu(m);
}

static LRESULT CALLBACK WordProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintBuffered(h, PaintWord); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_NCHITTEST: return HTCAPTION;
    case WM_NCLBUTTONDBLCLK: WtToggle(); InvalidateRect(h, NULL, FALSE); return 0;
    case WM_NCRBUTTONUP: WtMenu(h, GET_X_LPARAM(l), GET_Y_LPARAM(l)); return 0;
    case WM_EXITSIZEMOVE: {
        RECT r;
        GetWindowRect(h, &r);
        g_s.wtX = r.left;
        g_s.wtY = r.top;
        SaveSettings();
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(w);
        if (id == W_TOGGLE) WtToggle();
        else if (id == W_ADD) WtAdd(1);
        else if (id == W_SUB) WtAdd(-1);
        else if (id == W_RESET) WtReset();
        else if (id == W_THEME) g_s.wtTheme = 1 - g_s.wtTheme;
        else if (id == W_MAIN) { ShowWindow(g_main, SW_RESTORE); SetForegroundWindow(g_main); }
        else if (id == W_CLOSE) { g_s.wtOn = false; ApplyWord(); return 0; }
        else if (id >= W_SESS && id < W_SESS + 1000) {
            g_s.wtSession = id - W_SESS;
            if (g_wtDone && g_wtElapsed < (ULONGLONG)g_s.wtSession * 60000ULL) g_wtDone = false;
        }
        else if (id >= W_IV && id < W_IV + 1000) { g_s.wtIntervalSec = id - W_IV; g_wtIvElapsed = 0; }
        else if (id >= W_TGT && id < W_TGT + 1000) g_s.wtTarget = id - W_TGT;
        else if (id > W_OP && id <= W_OP + 100) {
            g_s.wtOpacity = id - W_OP;
            SetLayeredWindowAttributes(h, 0, (BYTE)(g_s.wtOpacity * 255 / 100), LWA_ALPHA);
        }
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

static void ApplyWord() {
    if (!g_s.wtOn) {
        if (g_wtWnd) {
            g_wtRunning = false;  // closing the window pauses it
            UnregisterHotKey(g_main, HK_WTOG);
            UnregisterHotKey(g_main, HK_WADD);
            UnregisterHotKey(g_main, HK_WSUB);
            DestroyWindow(g_wtWnd);
            g_wtWnd = NULL;
            HFONT* fs[] = { &g_wBig, &g_wMid, &g_wSmall, &g_wTiny };
            for (HFONT* f : fs) if (*f) { DeleteObject(*f); *f = NULL; }
        }
        return;
    }
    if (g_wtWnd) return;
    g_wBig = MakeFont(DPI(46), FW_BOLD, L"Consolas");
    g_wMid = MakeFont(DPI(16), FW_SEMIBOLD, L"Segoe UI");
    g_wSmall = MakeFont(DPI(14), FW_NORMAL, L"Segoe UI");
    g_wTiny = MakeFont(DPI(12), FW_NORMAL, L"Segoe UI");
    int W = DPI(300), H = DPI(150);
    int x = g_s.wtX, y = g_s.wtY;
    if (!PosVisible(x, y, W)) { x = DPI(80); y = DPI(80); }
    g_wtWnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_NOACTIVATE,
                              L"FocusXWord", L"Word Timer", WS_POPUP, x, y, W, H, NULL, NULL,
                              GetModuleHandleW(NULL), NULL);
    SetLayeredWindowAttributes(g_wtWnd, 0, (BYTE)(g_s.wtOpacity * 255 / 100), LWA_ALPHA);
    SetWindowRgn(g_wtWnd, CreateRoundRectRgn(0, 0, W + 1, H + 1, DPI(18), DPI(18)), TRUE);
    ShowWindow(g_wtWnd, SW_SHOWNOACTIVATE);
    const UINT mods = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
    RegisterHotKey(g_main, HK_WTOG, mods, VK_F7);
    RegisterHotKey(g_main, HK_WADD, mods, VK_F8);
    RegisterHotKey(g_main, HK_WSUB, mods, VK_F9);
    g_wtLast = GetTickCount64();
}

// ------------------------------------------------------------------ settings window
enum { K_INT, K_STR, K_TIME, K_DBL, K_BOOL };
struct Field {
    int kind;
    const wchar_t* label;
    void* p;
    int lo, hi, maxlen;
    HWND h;
};
static std::vector<Field> g_fields;
static HWND g_setMsg = NULL;
static HFONT g_setFont = NULL, g_setFontB = NULL;
enum { ID_SAVE = 9001, ID_CLOSE, ID_RESETPOS };

static void SetFont(HWND h, HFONT f) { SendMessageW(h, WM_SETFONT, (WPARAM)f, TRUE); }

static void SaveFromWindow() {
    // validate everything first
    for (auto& f : g_fields) {
        if (f.kind == K_BOOL) continue;
        wchar_t raw[128] = {0};
        GetWindowTextW(f.h, raw, 127);
        std::wstring s(raw);
        bool ok = true;
        if (f.kind == K_INT) {
            wchar_t* e = NULL;
            long v = wcstol(raw, &e, 10);
            ok = !s.empty() && e && *e == 0 && v >= f.lo && v <= f.hi;
        } else if (f.kind == K_TIME) {
            ok = ParseHHMM(raw) >= 0;
        } else if (f.kind == K_DBL) {
            wchar_t* e = NULL;
            wcstod(raw, &e);
            ok = !s.empty() && e && *e == 0;
        }
        if (!ok) {
            wchar_t msg[160] = {0};
            if (f.kind == K_INT) WF(msg, L"Check '%ls' (%d-%d)", f.label, f.lo, f.hi);
            else if (f.kind == K_TIME) WF(msg, L"Check '%ls' (HH:MM)", f.label);
            else WF(msg, L"Check '%ls'", f.label);
            SetWindowTextW(g_setMsg, msg);
            return;
        }
    }
    for (auto& f : g_fields) {
        if (f.kind == K_BOOL) {
            *(bool*)f.p = SendMessageW(f.h, BM_GETCHECK, 0, 0) == BST_CHECKED;
            continue;
        }
        wchar_t raw[128] = {0};
        GetWindowTextW(f.h, raw, 127);
        if (f.kind == K_INT) *(int*)f.p = (int)wcstol(raw, NULL, 10);
        else if (f.kind == K_DBL) *(double*)f.p = wcstod(raw, NULL);
        else {
            if (f.kind == K_STR && !raw[0] && f.p == (void*)g_s.ntpServer) CopyW(raw, 128, L"pool.ntp.org");
            CopyW((wchar_t*)f.p, f.maxlen, raw);
        }
    }
    g_sleepWarned = false;
    ClampSettings();
    SaveSettings();
    SetRunAtLogin(g_s.runAtLogin);
    SetEvent(g_ntpWake);  // resync with new server / offset
    ApplyFloat();
    SetWindowTextW(g_setMsg, L"Saved. (Duration changes apply from the next phase.)");
}

static LRESULT CALLBACK SettingsProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_COMMAND:
        if (LOWORD(w) == ID_SAVE) SaveFromWindow();
        else if (LOWORD(w) == ID_CLOSE) DestroyWindow(h);
        else if (LOWORD(w) == ID_RESETPOS) { g_s.floatX = g_s.floatY = UNSET; ApplyFloat(); }
        return 0;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (h == g_setWnd) g_setWnd = NULL;
        g_fields.clear();
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void ShowSettings() {
    if (g_state == S_BREAK || g_state == S_SLEEP) return;
    if (g_setWnd) { ShowWindow(g_setWnd, SW_RESTORE); SetForegroundWindow(g_setWnd); return; }
    if (!g_setFont) {
        g_setFont = MakeFont(DPI(15), FW_NORMAL, L"Segoe UI");
        g_setFontB = MakeFont(DPI(15), FW_BOLD, L"Segoe UI");
    }
    int cw = DPI(1010), ch = DPI(530);
    RECT r = { 0, 0, cw, ch };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&r, style, FALSE);
    int ow = r.right - r.left, oh = r.bottom - r.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ow) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - oh) / 2;
    g_setWnd = CreateWindowExW(0, L"FocusXSettings", L"FocusX - Settings", style | WS_VISIBLE, sx, sy, ow, oh,
                               NULL, NULL, GetModuleHandleW(NULL), NULL);
    HINSTANCE hi = GetModuleHandleW(NULL);
    g_fields.clear();
    g_fields.reserve(32);

    int colx[3] = { DPI(20), DPI(350), DPI(680) };
    int coly[3] = { DPI(10), DPI(10), DPI(10) };
    int rowH = DPI(30);

    auto section = [&](int c, const wchar_t* t) {
        coly[c] += DPI(8);
        HWND s = CreateWindowExW(0, L"STATIC", t, WS_CHILD | WS_VISIBLE, colx[c], coly[c], DPI(300), DPI(22),
                                 g_setWnd, NULL, hi, NULL);
        SetFont(s, g_setFontB);
        coly[c] += DPI(26);
    };
    auto add = [&](int c, int kind, const wchar_t* label, void* p, int lo, int hi_, int maxlen) {
        Field f = { kind, label, p, lo, hi_, maxlen, NULL };
        int x = colx[c], y = coly[c];
        if (kind == K_BOOL) {
            f.h = CreateWindowExW(0, L"BUTTON", label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, x,
                                  y, DPI(310), DPI(24), g_setWnd, NULL, hi, NULL);
            SendMessageW(f.h, BM_SETCHECK, *(bool*)p ? BST_CHECKED : BST_UNCHECKED, 0);
        } else {
            HWND lb = CreateWindowExW(0, L"STATIC", label, WS_CHILD | WS_VISIBLE, x, y + DPI(3), DPI(215), DPI(22),
                                      g_setWnd, NULL, hi, NULL);
            SetFont(lb, g_setFont);
            wchar_t v[128] = {0};
            if (kind == K_INT) WF(v, L"%d", *(int*)p);
            else if (kind == K_DBL) WF(v, L"%g", *(double*)p);
            else CopyW(v, 128, (wchar_t*)p);
            int ew = kind == K_STR ? DPI(95) : DPI(75);
            f.h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", v, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_CENTER,
                                  x + DPI(218), y, ew, DPI(24), g_setWnd, NULL, hi, NULL);
        }
        SetFont(f.h, g_setFont);
        g_fields.push_back(f);
        coly[c] += rowH;
    };

    section(0, L"TIMER");
    add(0, K_INT, L"Focus (minutes)", &g_s.workMin, 1, 240, 0);
    add(0, K_INT, L"Break (SECONDS)", &g_s.breakSec, 1, 3600, 0);
    add(0, K_INT, L"Pre-break beep (sec, 0=off)", &g_s.warnSec, 0, 600, 0);
    add(0, K_BOOL, L"Auto-start focus on launch", &g_s.autostart, 0, 0, 0);
    add(0, K_INT, L"Auto-start delay (sec)", &g_s.autostartSec, 0, 60, 0);
    section(0, L"SLEEP");
    add(0, K_BOOL, L"Enable sleep lock", &g_s.sleepOn, 0, 0, 0);
    add(0, K_TIME, L"Sleep time (HH:MM, 24h)", g_s.sleepTime, 0, 0, 8);
    add(0, K_TIME, L"Wake time (HH:MM, 24h)", g_s.wakeTime, 0, 0, 8);
    add(0, K_STR, L"Your name", g_s.userName, 0, 0, 32);
    add(0, K_INT, L"'Let me in' grace (sec)", &g_s.graceSec, 10, 300, 0);
    add(0, K_BOOL, L"Shut PC down after the grace", &g_s.graceShutdown, 0, 0, 0);

    section(1, L"TIME");
    add(1, K_BOOL, L"Sync time with NTP", &g_s.useNtp, 0, 0, 0);
    add(1, K_STR, L"NTP server", g_s.ntpServer, 0, 0, 64);
    add(1, K_DBL, L"Manual time adjust (minutes)", &g_s.manualOffMin, 0, 0, 0);
    section(1, L"LOOK");
    add(1, K_INT, L"Block screen text size (%)", &g_s.blockScale, 30, 120, 0);
    section(1, L"OTHER");
    add(1, K_BOOL, L"Sounds", &g_s.sound, 0, 0, 0);
    add(1, K_BOOL, L"Start minimized", &g_s.startMin, 0, 0, 0);
    add(1, K_BOOL, L"Run at Windows startup", &g_s.runAtLogin, 0, 0, 0);

    section(2, L"FLOATING TIMER");
    add(2, K_BOOL, L"Show floating timer", &g_s.floatOn, 0, 0, 0);
    add(2, K_INT, L"Size (%)", &g_s.floatScale, 50, 300, 0);
    add(2, K_INT, L"Opacity (%)", &g_s.floatOpacity, 20, 100, 0);
    add(2, K_BOOL, L"Pin (locked + click-through)", &g_s.floatPinned, 0, 0, 0);
    add(2, K_BOOL, L"Show wall clock line", &g_s.floatClock, 0, 0, 0);
    HWND rp = CreateWindowExW(0, L"BUTTON", L"RESET POSITION", WS_CHILD | WS_VISIBLE | WS_TABSTOP, colx[2], coly[2] + DPI(6),
                              DPI(160), DPI(28), g_setWnd, (HMENU)(INT_PTR)ID_RESETPOS, hi, NULL);
    SetFont(rp, g_setFont);
    coly[2] += DPI(44);
    HWND hint = CreateWindowExW(0, L"STATIC",
                                L"Drag the timer to move it, right-click for its menu. A pinned timer ignores the mouse, "
                                L"so unpin it here to move it.\r\n\r\nThe Word timer is separate: toggle it from the main "
                                L"window, its options live in its right-click menu.",
                                WS_CHILD | WS_VISIBLE, colx[2], coly[2], DPI(310), DPI(130), g_setWnd, NULL, hi, NULL);
    SetFont(hint, g_setFont);

    HWND sv = CreateWindowExW(0, L"BUTTON", L"SAVE", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                              DPI(1010) / 2 - DPI(170), DPI(462), DPI(160), DPI(34), g_setWnd, (HMENU)(INT_PTR)ID_SAVE, hi, NULL);
    HWND cl = CreateWindowExW(0, L"BUTTON", L"CLOSE", WS_CHILD | WS_VISIBLE | WS_TABSTOP, DPI(1010) / 2 + DPI(10),
                              DPI(462), DPI(160), DPI(34), g_setWnd, (HMENU)(INT_PTR)ID_CLOSE, hi, NULL);
    SetFont(sv, g_setFontB);
    SetFont(cl, g_setFontB);
    g_setMsg = CreateWindowExW(0, L"STATIC", L"Duration changes apply from the next phase.", WS_CHILD | WS_VISIBLE | SS_CENTER,
                               0, DPI(502), DPI(1010), DPI(20), g_setWnd, NULL, hi, NULL);
    SetFont(g_setMsg, g_setFont);
}

// ------------------------------------------------------------------ main window
enum { B_MAIN, B_RESET, B_FLOAT, B_WORD, B_PIN, B_SET, B_COUNT };
static RECT g_btn[B_COUNT];
static HFONT g_fTitle = NULL, g_fBig = NULL, g_fMid = NULL, g_fBtn = NULL, g_fSmall = NULL, g_fSmall2 = NULL;

static void LayoutButtons() {
    int x1 = DPI(30), x2 = DPI(205), w = DPI(165), h = DPI(40);
    int ys[3] = { DPI(245), DPI(295), DPI(345) };
    for (int i = 0; i < 3; i++) {
        g_btn[i * 2] = { x1, ys[i], x1 + w, ys[i] + h };
        g_btn[i * 2 + 1] = { x2, ys[i], x2 + w, ys[i] + h };
    }
}

static bool BtnEnabled(int i) {
    bool locked = g_state == S_BREAK || g_state == S_SLEEP;
    switch (i) {
    case B_MAIN: return g_state == S_IDLE || g_state == S_FOCUS;
    case B_RESET: return !locked;
    case B_PIN: return g_s.floatOn;
    case B_SET: return !locked;
    default: return true;
    }
}

static void PaintMain(HDC dc, RECT rc) {
    FillSolid(dc, rc, C_BG);
    int W = rc.right;
    tm now = NowTm();
    COLORREF col = StateColor();

    // title bar strip
    RECT bar = { 0, 0, W, DPI(34) };
    FillSolid(dc, bar, C_BAR);
    RECT t1 = { DPI(16), 0, W / 2, DPI(34) };
    DrawTxt(dc, g_fBtn, C_BLUE, L"FOCUSX", t1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT t2 = { W / 2, 0, W - DPI(16), DPI(34) };
    DrawTxt(dc, g_fSmall2, RGB(85, 85, 85), L"WinAPI " VERSION_STR, t2, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    // state label
    const wchar_t* st = L"STANDBY";
    COLORREF stc = col;
    switch (g_state) {
    case S_FOCUS: st = g_paused ? L"PAUSED" : L"DEEP FOCUS"; if (g_paused) stc = C_WHITE; break;
    case S_BREAK: st = L"BREAK"; break;
    case S_SLEEP: st = L"SLEEP MODE"; break;
    default: break;
    }
    RECT r = { 0, DPI(44), W, DPI(84) };
    DrawTxt(dc, g_fTitle, stc, st, r);

    // big time
    wchar_t tmr[32] = {0};
    COLORREF tc = col;
    if (g_state == S_FOCUS || g_state == S_BREAK) Fmt(g_remaining, tmr, 32);
    else if (g_state == S_SLEEP) Fmt(SecsUntil(g_s.wakeTime, now), tmr, 32);
    else { WF(tmr, L"%02d:00", g_s.workMin); tc = RGB(85, 85, 85); }
    bool warn = g_state == S_FOCUS && !g_paused && g_s.warnSec > 0 && g_remaining <= g_s.warnSec;
    if (warn) tc = C_RED_T;
    r = { 0, DPI(88), W, DPI(170) };
    DrawTxt(dc, g_fBig, tc, tmr, r);

    // sub line
    wchar_t sub[128] = {0};
    int sl = (g_s.sleepOn && g_state != S_SLEEP) ? SecsUntil(g_s.sleepTime, now) : 999999;
    bool sw = sl <= 300;
    if (sw) WF(sub, L"SLEEP LOCK IN %d:%02d - SAVE YOUR WORK!", sl / 60, sl % 60);
    else if (warn) WF(sub, L"INPUT LOCK IN %ds - SAVE YOUR WORK!", (int)ceil(g_remaining));
    else if (g_state == S_FOCUS) WF(sub, L"Session %d  -  %ds break after this", g_sessionsDone + 1, g_s.breakSec);
    else if (g_state == S_SLEEP) WF(sub, L"Locked until %ls", g_s.wakeTime);
    else if (g_state == S_BREAK) CopyW(sub, 128, L"Input locked. Rest your eyes.");
    else CopyW(sub, 128, L"Ready.");
    r = { 0, DPI(172), W, DPI(200) };
    DrawTxt(dc, g_fMid, (sw || warn) ? C_RED_T : RGB(170, 170, 170), sub, r);

    // progress bar
    double frac = 0;
    if (g_state == S_FOCUS || g_state == S_BREAK) frac = g_remaining / std::max(1.0, g_phaseTotal);
    else if (g_state == S_SLEEP) frac = 1.0;
    RECT pb = { DPI(30), DPI(212), W - DPI(30), DPI(220) };
    FillSolid(dc, pb, RGB(38, 38, 38));
    RECT pf = { pb.left, pb.top, pb.left + (int)((pb.right - pb.left) * std::max(0.0, std::min(1.0, frac))), pb.bottom };
    FillSolid(dc, pf, col);

    // buttons
    auto btn = [&](int i, const wchar_t* text, COLORREF bg, COLORREF fg) {
        bool en = BtnEnabled(i);
        HBRUSH b = CreateSolidBrush(en ? bg : RGB(40, 40, 40));
        HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
        RoundRect(dc, g_btn[i].left, g_btn[i].top, g_btn[i].right + 1, g_btn[i].bottom + 1, DPI(10), DPI(10));
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(b);
        DrawTxt(dc, g_fBtn, en ? fg : RGB(100, 100, 100), text, g_btn[i]);
    };
    if (g_state == S_FOCUS) {
        btn(B_MAIN, g_paused ? L"CONTINUE" : L"PAUSE", g_paused ? C_GREEN : C_GREY, C_WHITE);
    } else {
        btn(B_MAIN, L"START", C_GREEN, C_WHITE);
    }
    btn(B_RESET, L"RESET", C_RED, C_WHITE);
    btn(B_FLOAT, g_s.floatOn ? L"FLOAT TIMER: ON" : L"FLOAT TIMER: OFF", RGB(42, 42, 42), g_s.floatOn ? C_BLUE : RGB(170, 170, 170));
    btn(B_WORD, g_s.wtOn ? L"WORD TIMER: ON" : L"WORD TIMER: OFF", RGB(42, 42, 42), g_s.wtOn ? C_GREEN_T : RGB(170, 170, 170));
    btn(B_PIN, g_s.floatPinned ? L"PIN FLOAT: ON" : L"PIN FLOAT: OFF", RGB(42, 42, 42), g_s.floatPinned ? C_BLUE : RGB(170, 170, 170));
    btn(B_SET, L"SETTINGS", RGB(42, 42, 42), C_WHITE);

    // separator
    RECT sp = { DPI(30), DPI(410), W - DPI(30), DPI(411) };
    FillSolid(dc, sp, RGB(51, 51, 51));

    // info lines
    int y = DPI(432);
    int step = DPI(28);
    wchar_t b[160] = {0};
    if (g_state == S_IDLE && g_autoDeadline) {
        int left = (int)std::max<LONGLONG>(0, ((LONGLONG)g_autoDeadline - (LONGLONG)GetTickCount64() + 999) / 1000);
        WF(b, L"Launching in %ds  (RESET to cancel)", left);
        DrawTxtAt(dc, g_fSmall, C_BLUE, b, W / 2, y, W, step / 2);
    }
    y += step;
    wchar_t fl[32] = {0};
    FmtLong(g_s.statFocus, fl, 32);
    WF(b, L"Today: %d sessions  |  %ls focused", g_s.statSessions, fl);
    DrawTxtAt(dc, g_fSmall, C_WHITE, b, W / 2, y, W, step / 2);
    y += step;
    if (g_s.sleepOn) {
        if (g_state == S_SLEEP) WF(b, L"Wake at %ls", g_s.wakeTime);
        else {
            wchar_t lg[32] = {0};
            FmtLong(SecsUntil(g_s.sleepTime, now), lg, 32);
            WF(b, L"Sleep at %ls  (in %ls)", g_s.sleepTime, lg);
        }
    } else CopyW(b, 160, L"Sleep lock: off");
    DrawTxtAt(dc, g_fSmall, C_BLUESFT, b, W / 2, y, W, step / 2);
    y += step;
    wchar_t d[48] = {0};
    wcsftime(d, 47, L"%A, %d %B %Y   %H:%M:%S", &now);
    DrawTxtAt(dc, g_fSmall, RGB(170, 170, 170), d, W / 2, y, W, step / 2);
    y += step;
    if (g_ntpState == 1) WF(b, L"NTP %ls  (%+.2fs)", g_s.ntpServer, g_ntpOffsetMs / 1000.0);
    else if (g_ntpState == 2) CopyW(b, 160, L"NTP unreachable - using system clock");
    else CopyW(b, 160, L"System clock");
    DrawTxtAt(dc, g_fSmall2, g_ntpState == 2 ? C_RED_T : (g_ntpState == 1 ? C_GREEN_T : RGB(119, 119, 119)), b,
              W / 2, y, W, step / 2);
}

static void OnClose() {
    if (g_state == S_BREAK || g_state == S_SLEEP) return;
    if (g_state == S_FOCUS &&
        MessageBoxW(g_main, L"A focus session is running. Quit anyway?", L"Quit FocusX", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    Unblock();
    HideOverlay();
    SaveSettings();
    DestroyWindow(g_main);
}

static void MainClick(int x, int y) {
    POINT p = { x, y };
    for (int i = 0; i < B_COUNT; i++) {
        if (!PtInRect(&g_btn[i], p) || !BtnEnabled(i)) continue;
        switch (i) {
        case B_MAIN: OnMain(); break;
        case B_RESET: ResetPomo(); break;
        case B_FLOAT: g_s.floatOn = !g_s.floatOn; ApplyFloat(); SaveSettings(); break;
        case B_WORD: g_s.wtOn = !g_s.wtOn; ApplyWord(); SaveSettings(); break;
        case B_PIN: g_s.floatPinned = !g_s.floatPinned; ApplyFloat(); SaveSettings(); break;
        case B_SET: ShowSettings(); break;
        }
        InvalidateRect(g_main, NULL, FALSE);
        return;
    }
}

static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        g_main = h;
        g_fTitle = MakeFont(DPI(26), FW_BOLD, L"Segoe UI");
        g_fBig = MakeFont(DPI(68), FW_BOLD, L"Verdana");
        g_fMid = MakeFont(DPI(15), FW_NORMAL, L"Segoe UI");
        g_fBtn = MakeFont(DPI(14), FW_BOLD, L"Segoe UI");
        g_fSmall = MakeFont(DPI(15), FW_NORMAL, L"Segoe UI");
        g_fSmall2 = MakeFont(DPI(12), FW_NORMAL, L"Segoe UI");
        LayoutButtons();
        RegisterHotKey(h, HK_POMO, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F6);
        SetTimer(h, 1, 100, NULL);
        return 0;
    case WM_TIMER:
        if (w == 1) {
            Logic();
            WtTick();
            if (g_overlay) {
                SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                InvalidateRect(g_overlay, NULL, FALSE);
            }
            if (g_bnWnd) {
                SetWindowPos(g_bnWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                InvalidateRect(g_bnWnd, NULL, FALSE);
            }
            if (!IsIconic(h)) InvalidateRect(h, NULL, FALSE);
            if (g_float && g_s.floatOn) InvalidateRect(g_float, NULL, FALSE);
        } else if (w == 3) {
            KillTaskMgr();
        }
        return 0;
    case WM_HOTKEY:
        if (w == HK_POMO) OnMain();
        else if (w == HK_WTOG) WtToggle();
        else if (w == HK_WADD) WtAdd(1);
        else if (w == HK_WSUB) WtAdd(-1);
        return 0;
    case WM_APP + 1: StartGrace(); return 0;  // "let me in" typed during the sleep lock
    case WM_LBUTTONDOWN: MainClick(GET_X_LPARAM(l), GET_Y_LPARAM(l)); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintBuffered(h, PaintMain); return 0;
    case WM_CLOSE: OnClose(); return 0;
    case WM_DESTROY:
        KillTimer(h, 1);
        UnregisterHotKey(h, HK_POMO);
        Unblock();
        HideOverlay();
        g_s.wtOn = g_s.wtOn;  // keep word-timer visibility for next launch
        SaveSettings();
        if (g_wtWnd) DestroyWindow(g_wtWnd);
        if (g_float) DestroyWindow(g_float);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ------------------------------------------------------------------ entry
static bool Reg(HINSTANCE hi, const wchar_t* name, WNDPROC proc, HBRUSH bg, HCURSOR cur) {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = proc;
    wc.hInstance = hi;
    wc.hCursor = cur;
    wc.hbrBackground = bg;
    wc.lpszClassName = name;
    return RegisterClassW(&wc) != 0;
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    HANDLE mtx = CreateMutexW(NULL, TRUE, L"Local\\FocusXWinApiSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;

    SetProcessDPIAware();
    HDC sdc = GetDC(NULL);
    g_dpi = GetDeviceCaps(sdc, LOGPIXELSX);
    ReleaseDC(NULL, sdc);
    srand((unsigned)GetTickCount());

    InitPaths();
    LoadSettings();
    g_lastTick = g_lastSave = GetTickCount64();
    if (g_s.autostart) g_autoDeadline = GetTickCount64() + (ULONGLONG)g_s.autostartSec * 1000ULL;

    HCURSOR arrow = LoadCursor(NULL, IDC_ARROW);
    Reg(hi, L"FocusXMain", MainProc, NULL, arrow);
    Reg(hi, L"FocusXOverlay", OverlayProc, NULL, NULL);
    Reg(hi, L"FocusXFloat", FloatProc, NULL, arrow);
    Reg(hi, L"FocusXWord", WordProc, NULL, arrow);
    Reg(hi, L"FocusXSettings", SettingsProc, GetSysColorBrush(COLOR_BTNFACE), arrow);
    Reg(hi, L"FocusXGrace", GraceProc, NULL, arrow);

    g_ntpWake = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE nt = CreateThread(NULL, 0, NtpThread, NULL, 0, NULL);
    if (nt) CloseHandle(nt);

    int cw = DPI(400), ch = DPI(580);
    RECT r = { 0, 0, cw, ch };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&r, style, FALSE);
    int ow = r.right - r.left, oh = r.bottom - r.top;
    int sx = (GetSystemMetrics(SM_CXSCREEN) - ow) / 2, sy = (GetSystemMetrics(SM_CYSCREEN) - oh) / 2;
    g_main = CreateWindowExW(0, L"FocusXMain", L"FocusX - Deep Work Protocol", style, sx, sy, ow, oh, NULL, NULL,
                             hi, NULL);
    ShowWindow(g_main, g_s.startMin ? SW_SHOWMINNOACTIVE : SW_SHOW);
    UpdateWindow(g_main);

    ApplyFloat();
    ApplyWord();

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (g_setWnd && IsDialogMessageW(g_setWnd, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (mtx) CloseHandle(mtx);
    return 0;
}
