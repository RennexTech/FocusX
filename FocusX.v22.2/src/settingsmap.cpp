#include "settingsmap.h"
#include <QMetaType>
#include <QSet>

namespace {
struct Range { const char *k; int lo, hi; };
const Range kRanges[] = {
    {"workMin", 1, 240}, {"breakSec", 5, 3600}, {"longBreakEvery", 0, 12}, {"longBreakMin", 1, 60},
    {"warnSec", 0, 600}, {"autoRunSec", 0, 60}, {"skipHoldSec", 1, 15},
    {"graceSec", 10, 300}, {"volume", 0, 100}, {"overlayScale", 50, 140},
    {"fcSize", 120, 900}, {"fcOpacity", 15, 100}, {"ftScale", 50, 300}, {"ftOpacity", 15, 100},
    {"ambientVol", 0, 100}, {"dailyGoal", 1, 30}, {"ttDays", 5, 7}, {"uiScale", 80, 150},
    {"clockNumScale", 60, 150}, {"clockHandScale", 50, 200}, {"fcGlassAlpha", 5, 95}, {"ftGlassAlpha", 5, 95}, {"ftRadius", 0, 40},
};
}

SettingsMap::SettingsMap(QObject *parent)
    : QQmlPropertyMap(this, parent),
      m_qs(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("FocusX"), QStringLiteral("settings")) {
    m_def = {
        // pomodoro
        {"workMin", 40}, {"breakSec", 120}, {"longBreakEvery", 0}, {"longBreakMin", 15}, {"warnSec", 20},
        {"autoNext", true}, {"autoRun", true}, {"autoRunSec", 7}, {"dailyGoal", 8},
        // discipline
        {"mode", "hardcore"}, {"lockKeyboard", true}, {"lockMouse", true}, {"blackout", true},
        {"allowSkip", false}, {"skipHoldSec", 4}, {"killTaskMgr", true}, {"breathing", true},
        // sleep lock
        {"sleepOn", false}, {"sleepTime", "23:00"}, {"wakeTime", "04:00"}, {"userName", ""},
        {"graceEnabled", true}, {"graceSec", 60}, {"graceShutdown", true},
        // time
        {"useNtp", true}, {"ntpServer", "pool.ntp.org"}, {"manualOffsetMin", 0.0},
        // system
        {"autostart", false}, {"startMinimized", false}, {"closeToTray", true}, {"sound", true},
        {"volume", 70}, {"notify", true}, {"hotkeys", true},
        // look
        {"theme", "Cyber Blue"}, {"accent", ""}, {"overlayScale", 100}, {"uiScale", 100}, {"funOn", true},
        // analog clock (in the app)
        {"clockStyle", "classic"}, {"clockNumbers", true}, {"clockTicks", true}, {"clockSeconds", true},
        {"clockSmooth", true}, {"clockDate", true}, {"clockRing", true}, {"clockDigital", false}, {"clock24h", true},
        // floating analog clock
        {"fcOn", false}, {"fcSize", 280}, {"fcOpacity", 92}, {"fcBg", "glass"}, {"fcClickThrough", false},
        {"fcOnTop", true}, {"fcX", -1}, {"fcY", -1},
        // floating digital timer
        {"ftOn", true}, {"ftScale", 100}, {"ftOpacity", 90}, {"ftBg", "solid"}, {"ftClickThrough", false},
        {"ftOnTop", true}, {"ftShowClock", true}, {"ftX", -1}, {"ftY", -1},
        // timetable
        {"ttProgressColor", "#00E676"}, {"ttMode", "clock"}, {"ttDrives", true}, {"ttDays", 7},
        // ambient
        {"ambient", "off"}, {"ambientVol", 40}, {"ambientBreaks", false},
        // distraction blocker
        {"blockerOn", false}, {"blockList", ""},
        // clock colours ("" = follow theme)
        {"clockFaceColor", ""}, {"clockNumColor", ""}, {"clockHandColor", ""}, {"clockSecColor", ""}, {"clockTickColor", ""},
        {"clockNumScale", 100}, {"clockHandScale", 100}, {"clockBorder", true},
        {"fcGlassAlpha", 55}, {"ftGlassAlpha", 55}, {"ftBgColor", ""}, {"ftTextColor", ""}, {"ftRadius", 14}, {"ftFont", "mono"},
        // break screen look
        {"overlayBg", "#0A0A0A"}, {"overlayTint", ""},
        // hardcore day: epoch ms until which timer/discipline/sleep settings are locked
        {"hcUntil", 0.0},
        // hooks (run a command on events)
        {"hookFocus", ""}, {"hookBreak", ""}, {"hookDone", ""},
    };
    for (auto it = m_def.cbegin(); it != m_def.cend(); ++it) {
        QVariant v = m_qs.value(it.key(), it.value());
        insert(it.key(), coerce(it.key(), v));
    }
    connect(this, &QQmlPropertyMap::valueChanged, this, [this](const QString &k, const QVariant &v) {
        persist(k, v);
        emit keyChanged(k);
    });
}

QVariant SettingsMap::coerce(const QString &key, const QVariant &v) const {
    const QVariant def = m_def.value(key);
    if (!def.isValid()) return v;
    QVariant out = v;
    if (def.typeId() == QMetaType::Bool) {
        if (v.typeId() == QMetaType::QString) {
            const QString t = v.toString().toLower();
            out = (t == "true" || t == "1" || t == "yes");
        } else out = v.toBool();
    } else if (def.typeId() == QMetaType::Int) {
        int n = v.toString().isEmpty() ? def.toInt() : qRound(v.toDouble());
        for (const Range &r : kRanges)
            if (key == QLatin1String(r.k)) n = qBound(r.lo, n, r.hi);
        out = n;
    } else if (def.typeId() == QMetaType::Double) {
        out = v.toDouble();
    } else {
        out = v.toString();
    }
    return out;
}

bool SettingsMap::isProtected(const QString &k) {
    static const QSet<QString> p = {"workMin", "breakSec", "longBreakEvery", "longBreakMin", "autoNext", "autoRun", "mode",
        "lockKeyboard", "lockMouse", "blackout", "allowSkip", "killTaskMgr", "sleepOn", "sleepTime", "wakeTime",
        "graceEnabled", "graceSec", "graceShutdown", "useNtp", "ntpServer", "manualOffsetMin", "hcUntil"};
    return p.contains(k);
}

QVariant SettingsMap::updateValue(const QString &key, const QVariant &input) {
    if (!m_bypass && isProtected(key) && hardcoreActive()) return value(key);   // Hardcore Day: change refused
    QVariant v = coerce(key, input);
    if (!m_applying && (key == "lockKeyboard" || key == "lockMouse" || key == "blackout" || key == "allowSkip")) {
        m_applying = true;
        insert("mode", "custom");
        persist("mode", "custom");
        m_applying = false;
    }
    return v;
}

void SettingsMap::persist(const QString &key, const QVariant &v) {
    m_qs.setValue(key, v);
    m_qs.sync();
}

void SettingsMap::put(const QString &key, const QVariant &v) {
    if (!m_bypass && isProtected(key) && hardcoreActive()) return;
    QVariant c = coerce(key, v);
    insert(key, c);
    persist(key, c);
    emit keyChanged(key);
}

void SettingsMap::applyMode(const QString &mode) {
    m_applying = true;
    if (mode == "hardcore") {
        put("lockKeyboard", true); put("lockMouse", true); put("blackout", true); put("allowSkip", false);
    } else if (mode == "chill") {
        put("lockKeyboard", false); put("lockMouse", false); put("blackout", true); put("allowSkip", true);
    } else if (mode == "zen") {
        put("lockKeyboard", false); put("lockMouse", false); put("blackout", false); put("allowSkip", true);
    }
    put("mode", mode);
    m_applying = false;
}

void SettingsMap::applyPreset(int workMin, int breakSec) {
    put("workMin", workMin);
    put("breakSec", breakSec);
}

void SettingsMap::resetDefaults() {
    if (hardcoreActive()) return;
    static const QStringList keep = {"fcX", "fcY", "ftX", "ftY"};
    for (auto it = m_def.cbegin(); it != m_def.cend(); ++it)
        if (!keep.contains(it.key())) put(it.key(), it.value());
}
