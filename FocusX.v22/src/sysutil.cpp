#include "sysutil.h"
#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSettings>
#include <QDesktopServices>
#include <QUrl>
#include <QClipboard>
#include <QGuiApplication>
#include <QDebug>
#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#endif

SysUtil::SysUtil(QObject *parent) : QObject(parent) {}

QString SysUtil::platform() const {
#if defined(Q_OS_WIN)
    return "windows";
#elif defined(Q_OS_MACOS)
    return "macos";
#else
    return "linux";
#endif
}

QString SysUtil::dataDir() const {
    const QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(d);
    return d;
}

void SysUtil::setAutostart(bool on) {
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
#if defined(Q_OS_WIN)
    QSettings run("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run", QSettings::NativeFormat);
    if (on) run.setValue("FocusX", "\"" + exe + "\" --autostart");
    else run.remove("FocusX");
#elif defined(Q_OS_MACOS)
    const QString p = QDir::homePath() + "/Library/LaunchAgents/com.focusx.app.plist";
    if (on) {
        QDir().mkpath(QDir::homePath() + "/Library/LaunchAgents");
        QFile f(p);
        if (f.open(QIODevice::WriteOnly))
            f.write(("<?xml version=\"1.0\" encoding=\"UTF-8\"?><plist version=\"1.0\"><dict><key>Label</key><string>com.focusx.app</string>"
                     "<key>ProgramArguments</key><array><string>" + exe + "</string><string>--autostart</string></array>"
                     "<key>RunAtLoad</key><true/></dict></plist>").toUtf8());
    } else QFile::remove(p);
#else
    const QString dir = QDir::homePath() + "/.config/autostart";
    const QString p = dir + "/focusx.desktop";
    if (on) {
        QDir().mkpath(dir);
        QFile f(p);
        if (f.open(QIODevice::WriteOnly))
            f.write(("[Desktop Entry]\nType=Application\nName=FocusX\nExec=\"" + exe + "\" --autostart\nX-GNOME-Autostart-enabled=true\n").toUtf8());
    } else QFile::remove(p);
#endif
}

bool SysUtil::shutdownPc() {
    if (!qEnvironmentVariableIsEmpty("FOCUSX_DRYRUN")) { qInfo() << "[dry-run] would shut down the PC"; return true; }
#if defined(Q_OS_WIN)
    HANDLE tok; TOKEN_PRIVILEGES tp = {};
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) {
        LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid);
        tp.PrivilegeCount = 1; tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(tok, FALSE, &tp, 0, nullptr, nullptr);
        CloseHandle(tok);
    }
    return ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE, 0) != 0;
#elif defined(Q_OS_MACOS)
    return QProcess::startDetached("osascript", {"-e", "tell app \"System Events\" to shut down"});
#else
    return QProcess::startDetached("systemctl", {"poweroff"});
#endif
}

void SysUtil::killTaskMgr() {
#ifdef Q_OS_WIN
    killProcesses({"taskmgr.exe"});
#endif
}

void SysUtil::killProcesses(const QStringList &names) {
    if (names.isEmpty()) return;
#ifdef Q_OS_WIN
    QStringList want;
    for (QString n : names) { n = n.trimmed().toLower(); if (n.isEmpty()) continue; if (!n.endsWith(".exe")) n += ".exe"; want << n; }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) do {
        if (want.contains(QString::fromWCharArray(pe.szExeFile).toLower())) {
            if (pe.th32ProcessID == GetCurrentProcessId()) continue;
            if (HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID)) { TerminateProcess(p, 0); CloseHandle(p); }
        }
    } while (Process32NextW(snap, &pe));
    CloseHandle(snap);
#else
    for (const QString &n : names) {
        const QString t = n.trimmed();
        if (!t.isEmpty() && t != "focusx") QProcess::startDetached("pkill", {"-x", t});
    }
#endif
}

void SysUtil::runHook(const QString &cmd, const QString &event, const QString &task, int minutes) {
    if (cmd.trimmed().isEmpty()) return;
    QProcess p;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("FOCUSX_EVENT", event);
    env.insert("FOCUSX_TASK", task);
    env.insert("FOCUSX_MINUTES", QString::number(minutes));
    p.setProcessEnvironment(env);
#ifdef Q_OS_WIN
    p.setProgram("cmd"); p.setArguments({"/c", cmd});
#else
    p.setProgram("sh"); p.setArguments({"-c", cmd});
#endif
    p.startDetached();
}

void SysUtil::openPath(const QString &path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }
void SysUtil::copyText(const QString &text) { QGuiApplication::clipboard()->setText(text); }
QString SysUtil::readFileText(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

// ---------------------------------------------------------------- hotkeys
HotkeyFilter::HotkeyFilter(QObject *parent) : QObject(parent) {}
HotkeyFilter::~HotkeyFilter() { setEnabled(false); }
#ifdef Q_OS_WIN
void HotkeyFilter::setEnabled(bool on) {
    if (on == m_on) return;
    m_on = on;
    for (int i = 6; i <= 9; ++i) {
        if (on) RegisterHotKey(nullptr, 100 + i, MOD_CONTROL | MOD_ALT, VK_F1 + (i - 1));
        else UnregisterHotKey(nullptr, 100 + i);
    }
}
bool HotkeyFilter::nativeEventFilter(const QByteArray &type, void *msg, qintptr *) {
    if (type == "windows_generic_MSG") {
        MSG *m = static_cast<MSG *>(msg);
        if (m->message == WM_HOTKEY && m->wParam >= 106 && m->wParam <= 109) { emit hotkey(int(m->wParam) - 100); return true; }
    }
    return false;
}
#else
void HotkeyFilter::setEnabled(bool on) { m_on = on; }
bool HotkeyFilter::nativeEventFilter(const QByteArray &, void *, qintptr *) { return false; }
#endif
