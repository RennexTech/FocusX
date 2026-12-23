#include "pomodoro.h"
#include <cmath>

static const double kSpeed = qEnvironmentVariable("FOCUSX_SPEEDUP", "1").toDouble();
#define NOWMS() qint64(m_mono.elapsed() * kSpeed)
#include <QRegularExpression>

Pomodoro::Pomodoro(SettingsMap *s, TimeSource *ts, SoundEngine *snd, InputLocker *lk, SysUtil *sys, Fun *fun, Stats *st, Tasks *tk, QObject *parent)
    : QObject(parent), m_s(s), m_ts(ts), m_snd(snd), m_lk(lk), m_sys(sys), m_fun(fun), m_st(st), m_tk(tk) {
    m_mono.start();
    connect(&m_timer, &QTimer::timeout, this, &Pomodoro::logic);
    m_timer.start(200);
    connect(m_lk, &InputLocker::charTyped, this, [this](int vk) {
        if (vk == 8) { if (!m_typed.isEmpty()) m_typed.chop(1); }
        else feed(QChar(vk).toLower());
    });
    connect(m_tk, &Tasks::changed, this, &Pomodoro::tick);
    if (m_s->b("autoRun") || m_s->hardcoreActive()) m_autoDeadline = NOWMS() + qint64(m_s->i("autoRunSec")) * 1000;
}

double Pomodoro::remaining() const {
    if (m_state == Idle) return m_s->i("workMin") * 60.0;
    if (m_state == Sleep) return secsUntil(m_s->s("wakeTime"), m_ts->now());
    return qMax(0.0, m_remaining);
}
double Pomodoro::elapsedFrac() const {
    if (m_state == Focus || m_state == Break) return qBound(0.0, 1.0 - m_remaining / qMax(1.0, m_total), 1.0);
    return m_state == Sleep ? 1.0 : 0.0;
}
QString Pomodoro::timeText() const {
    const int s = int(std::ceil(remaining()));
    if (s >= 3600) return QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
    return QStringLiteral("%1:%2").arg(s / 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}
QString Pomodoro::label() const {
    switch (m_state) {
    case Idle: return QStringLiteral("STANDBY");
    case Focus: return m_paused ? QStringLiteral("PAUSED") : QStringLiteral("FOCUS");
    case Break: return QStringLiteral("BREAK");
    default: return QStringLiteral("SLEEP");
    }
}
bool Pomodoro::warning() const {
    return m_state == Focus && !m_paused && m_s->i("warnSec") > 0 && m_remaining <= m_s->i("warnSec");
}
QString Pomodoro::task() const { return m_slotActive ? m_slotTask : m_tk->activeText(); }
int Pomodoro::graceLeft() const { return m_grace ? qMax(0, int(std::ceil((m_graceDeadline - NOWMS()) / 1000.0))) : 0; }
int Pomodoro::autoCountdown() const {
    if (m_state != Idle || m_autoDeadline <= 0) return -1;
    return qMax(0, int(std::ceil((m_autoDeadline - NOWMS()) / 1000.0)));
}
bool Pomodoro::canSkip() const { return m_state == Break && m_s->b("allowSkip") && !hardcoreActive(); }

QString Pomodoro::hardcoreLeft() const {
    if (!hardcoreActive()) return QString();
    const qint64 ms = qint64(m_s->d("hcUntil")) - m_ts->now().toMSecsSinceEpoch();
    const int m = int(ms / 60000);
    return QStringLiteral("%1h %2m").arg(m / 60).arg(m % 60, 2, 10, QChar('0'));
}
QString Pomodoro::sleepLine() const {
    const QString n = m_s->s("userName");
    return QStringLiteral("Good night%1. Wake up lock ends at %2.").arg(n.isEmpty() ? QString() : ", " + n).arg(m_s->s("wakeTime"));
}

int Pomodoro::secsUntil(const QString &hhmm, const QDateTime &now) const {
    const QStringList p = hhmm.split(':');
    const int m = p.size() == 2 ? p[0].toInt() * 60 + p[1].toInt() : 0;
    const int cur = now.time().hour() * 3600 + now.time().minute() * 60 + now.time().second();
    int d = m * 60 - cur;
    if (d <= 0) d += 86400;
    return d;
}
bool Pomodoro::inSleepWindow(const QDateTime &now) const {
    if (!m_s->b("sleepOn")) return false;
    auto mins = [](const QString &t) { const QStringList p = t.split(':'); return p.size() == 2 ? p[0].toInt() * 60 + p[1].toInt() : -1; };
    const int st = mins(m_s->s("sleepTime")), wk = mins(m_s->s("wakeTime"));
    if (st < 0 || wk < 0 || st == wk) return false;
    const int t = now.time().hour() * 60 + now.time().minute();
    return st > wk ? (t >= st || t < wk) : (st <= t && t < wk);
}

// ------------------------------------------------------------------ locks / overlay
void Pomodoro::setOverlay(bool on) {
    if (m_overlay == on) return;
    m_overlay = on;
    emit overlayChanged();
}
void Pomodoro::lockNow(bool full) {
    const bool kb = full || m_s->b("lockKeyboard"), ms = full || m_s->b("lockMouse");
    if (kb || ms) m_lk->lock(kb, ms);
    if ((kb || ms) && m_s->b("killTaskMgr")) m_sys->killTaskMgr();
}
void Pomodoro::unlockNow() { m_lk->unlock(); }

// ------------------------------------------------------------------ transitions
void Pomodoro::startFocus() {
    setOverlay(false);
    unlockNow();
    m_state = Focus; m_paused = false; m_autoDeadline = 0;
    double mins = m_slotActive && m_slotFocusMin > 0 ? m_slotFocusMin : m_s->i("workMin");
    m_total = mins * 60.0;
    if (m_slotActive && m_slotRem) m_total = qMin(m_total, qMax(5.0, m_slotRem()));
    m_remaining = m_total;
    m_deadline = NOWMS() + qint64(m_total * 1000);
    m_focusElapsed = 0; m_warned = 0;
    m_snd->play("start");
    m_snd->setAmbientPaused(false);
    m_sys->runHook(m_s->s("hookFocus"), "focus", task(), int(mins));
    changed();
}

void Pomodoro::finishFocus(bool slotCut) {
    const double mins = slotCut ? m_focusElapsed / 60.0 : m_total / 60.0;
    if (mins >= 1.0) {
        m_st->record(task(), mins, true);
        if (!m_slotActive) m_tk->addPomo();
        ++m_done;
    }
    m_sys->runHook(m_s->s("hookDone"), "focus_done", task(), int(mins));
    if (slotCut) return;
    const int every = m_s->i("longBreakEvery");
    const bool longB = every > 0 && m_done % every == 0;
    double brk = m_slotActive && m_slotBreakSec > 0 ? m_slotBreakSec : (longB ? m_s->i("longBreakMin") * 60.0 : m_s->i("breakSec"));
    startBreak(brk);
}

void Pomodoro::startBreak(double sec) {
    m_state = Break; m_paused = false;
    m_total = qMax(5.0, sec);
    m_remaining = m_total;
    m_deadline = NOWMS() + qint64(m_total * 1000);
    m_card = {{"line", m_fun->line()}, {"joke", m_fun->joke()}, {"tip", m_fun->tip()}, {"meme", m_fun->meme()}};
    setOverlay(m_s->b("blackout"));
    lockNow(false);
    m_snd->play("break");
    if (!m_s->b("ambientBreaks")) m_snd->setAmbientPaused(true);
    emit toast("Break time", m_fun->tip());
    m_sys->runHook(m_s->s("hookBreak"), "break", task(), int(m_total / 60));
    changed();
}

void Pomodoro::endBreak() {
    unlockNow();
    setOverlay(false);
    m_snd->setAmbientPaused(false);
    if (m_slotActive && (!m_slotRem || m_slotRem() < 30)) { goIdle(); return; }
    if (m_s->b("autoNext") || m_slotActive) startFocus(); else { m_snd->play("done"); goIdle(); }
}

void Pomodoro::goIdle() {
    unlockNow();
    setOverlay(false);
    m_state = Idle; m_paused = false; m_remaining = 0;
    m_snd->setAmbientPaused(false);
    changed();
}

void Pomodoro::startPause() {
    if (m_state == Idle) { startFocus(); return; }
    if (m_state != Focus) return;
    if (hardcoreActive()) return;   // no pausing on a Hardcore Day
    if (m_paused) { m_deadline = NOWMS() + qint64(m_remaining * 1000); m_paused = false; }
    else m_paused = true;
    emit tick();
}

void Pomodoro::reset() {
    if (m_state == Break || m_state == Sleep || hardcoreActive()) return;
    m_autoDeadline = 0;
    m_done = 0;
    goIdle();
}

void Pomodoro::abandon() {
    if (m_state != Focus || hardcoreActive()) return;
    if (m_focusElapsed >= 60) m_st->record(task(), m_focusElapsed / 60.0, false);
    goIdle();
}

void Pomodoro::skipBreak() { if (canSkip()) endBreak(); }

void Pomodoro::beginSlot(const QString &title, int focusMin, int breakSec) {
    if (!m_s->b("ttDrives") || hardcoreActive()) return;
    if (m_state == Focus) finishFocus(true);
    m_slotActive = true; m_slotTask = title; m_slotFocusMin = focusMin; m_slotBreakSec = breakSec;
    if (m_state == Sleep || m_grace) { emit stateChanged(); return; }
    startFocus();
}
void Pomodoro::endSlot() {
    if (!m_slotActive || hardcoreActive()) return;
    if (m_state == Focus) finishFocus(true);
    m_slotActive = false; m_slotTask.clear();
    if (m_state == Focus || m_state == Break) goIdle();
    else emit stateChanged();
}

// ------------------------------------------------------------------ sleep lock + "let me in"
void Pomodoro::enterSleep() {
    if (m_state == Focus) finishFocus(true);
    m_state = Sleep; m_paused = false; m_grace = false; m_graceUsed = false; m_typed.clear();
    m_card = {{"line", m_fun->line()}, {"joke", m_fun->joke()}, {"tip", m_fun->tip()}, {"meme", m_fun->meme()}};
    setOverlay(true);
    lockNow(true);
    m_snd->play("alarm");
    changed();
}
void Pomodoro::exitSleep() {
    m_grace = false; m_graceUsed = false;
    unlockNow(); setOverlay(false);
    m_sleepWarned = 0;
    m_state = Idle;
    startFocus();
}
void Pomodoro::feed(QChar c) {
    if (m_state != Sleep || m_grace || m_graceUsed || !m_s->b("graceEnabled")) return;
    if (!c.isLetter()) return;
    m_typed += c.toLower();
    if (m_typed.size() > 7) m_typed.remove(0, m_typed.size() - 7);
    if (m_typed == "letmein") { m_typed.clear(); startGrace(); }
}
void Pomodoro::typedText(const QString &t) { for (QChar c : t) feed(c); }

void Pomodoro::startGrace() {
    if (m_state != Sleep || m_grace || m_graceUsed) return;
    m_grace = true; m_graceUsed = true; m_graceBeep = -1;
    m_graceDeadline = NOWMS() + qint64(m_s->i("graceSec")) * 1000;
    setOverlay(false);
    unlockNow();       // so you can save your work; Task Manager stays blocked
    m_snd->play("alarm", true);
    emit tick();
}
void Pomodoro::endGrace() {
    m_grace = false;
    if (m_s->b("graceShutdown") && m_sys->shutdownPc()) { emit tick(); return; }
    setOverlay(true);
    lockNow(true);
    emit tick();
}
void Pomodoro::shutdownNow() { m_sys->shutdownPc(); }

// ------------------------------------------------------------------ main loop
void Pomodoro::logic() {
    const qint64 mono = NOWMS();
    const double dt = qMin((mono - m_lastMono) / 1000.0, 2.0 * kSpeed);
    m_lastMono = mono;
    const QDateTime now = m_ts->now();

    const bool inSleep = inSleepWindow(now);
    if (inSleep && m_state != Sleep) enterSleep();
    else if (m_state == Sleep && !inSleep) exitSleep();

    if (m_grace) {
        const int gs = graceLeft();
        if (gs <= 10 && gs > 0 && gs != m_graceBeep) { m_graceBeep = gs; m_snd->play("tick", true); }
        if (mono >= m_graceDeadline) endGrace();
    }

    // sleep warnings: 5 min and 2 min before bedtime
    if (m_s->b("sleepOn") && m_state != Sleep) {
        const int left = secsUntil(m_s->s("sleepTime"), now);
        if (left <= 120) { if (!(m_sleepWarned & 2)) { m_sleepWarned |= 3; m_snd->play("alarm", true); emit toast("Bedtime in 2 minutes", "Save your work."); } }
        else if (left <= 300) { if (!(m_sleepWarned & 1)) { m_sleepWarned |= 1; m_snd->play("warn", true); emit toast("Bedtime in 5 minutes", "Start wrapping up."); } }
        else m_sleepWarned = 0;
    }

    const bool hc = hardcoreActive();
    if (hc != m_hcWas) {
        m_hcWas = hc;
        if (!hc) { m_snd->play("done", true); emit toast("Hardcore Day complete", "You did the whole day. Legend."); }
    }
    if (hc && m_state == Idle && m_autoDeadline <= 0) m_autoDeadline = mono + 1500;   // never idle on a Hardcore Day

    if (m_state == Idle) {
        if (m_autoDeadline > 0 && mono >= m_autoDeadline) { m_autoDeadline = 0; startFocus(); }
    } else if ((m_state == Focus || m_state == Break) && !m_paused) {
        m_remaining = (m_deadline - mono) / 1000.0;
        if (m_state == Focus) {
            m_focusElapsed += dt;
            const int w = m_s->i("warnSec");
            if (w > 0) {
                const int marks[2] = {w, w > 10 ? 10 : 0};
                for (int i = 0; i < 2; ++i)
                    if (marks[i] > 0 && m_remaining <= marks[i] && !(m_warned & (1 << i))) {
                        m_warned |= (1 << i);
                        m_snd->play("warn", true);
                        if (i == 0) emit toast("Break incoming", QString::number(w) + " seconds left. Save your work.");
                        break;
                    }
            }
            if (m_s->b("blockerOn") && mono - m_lastKill > 3000) {
                m_lastKill = mono;
                m_sys->killProcesses(m_s->s("blockList").split(QRegularExpression("[,;\\n]"), Qt::SkipEmptyParts));
            }
        }
        if (m_remaining <= 0) {
            if (m_state == Focus) finishFocus(); else endBreak();
        }
    }

    // keep Task Manager closed while locked
    if ((m_lk->locked() || m_state == Sleep) && m_s->b("killTaskMgr") && mono - m_lastKill > 700 && m_state != Focus) {
        m_lastKill = mono;
        m_sys->killTaskMgr();
    }
    emit tick();
}

bool Pomodoro::startHardcoreDay(int workMin, int breakSec, bool sleepOn, const QString &sleepTime, const QString &wakeTime, int hours) {
    if (hardcoreActive()) return false;
    m_s->setBypass(true);
    m_s->put("workMin", workMin);
    m_s->put("breakSec", breakSec);
    m_s->put("longBreakEvery", 0);
    m_s->put("autoNext", true);
    m_s->put("autoRun", true);
    m_s->put("sleepOn", sleepOn);
    if (sleepOn) { m_s->put("sleepTime", sleepTime); m_s->put("wakeTime", wakeTime); }
    m_s->applyMode("hardcore");
    m_s->put("killTaskMgr", true);
    m_s->put("hcUntil", double(m_ts->now().toMSecsSinceEpoch()) + hours * 3600000.0);
    m_s->setBypass(false);
    m_slotActive = false; m_slotTask.clear();
    m_hcWas = true;
    m_snd->play("alarm", true);
    if (m_state == Focus) finishFocus(true);   // keep what was done, restart on the committed length
    if (m_state == Idle || m_state == Focus) startFocus(); else changed();
    return true;
}

void Pomodoro::shutdown() {
    unlockNow();
    setOverlay(false);
}
