#pragma once
#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QVariantMap>
#include <QDateTime>
#include <functional>
#include "settingsmap.h"
#include "timesource.h"
#include "soundengine.h"
#include "inputlocker.h"
#include "sysutil.h"
#include "fun.h"
#include "stats.h"
#include "tasks.h"

// The brain: idle / focus / break / sleep state machine (port of the WinAPI FocusX logic).
class Pomodoro : public QObject {
    Q_OBJECT
    Q_PROPERTY(int state READ state NOTIFY stateChanged)               // 0 idle 1 focus 2 break 3 sleep
    Q_PROPERTY(bool paused READ paused NOTIFY tick)
    Q_PROPERTY(double remaining READ remaining NOTIFY tick)
    Q_PROPERTY(double total READ total NOTIFY tick)
    Q_PROPERTY(double elapsedFrac READ elapsedFrac NOTIFY tick)
    Q_PROPERTY(QString timeText READ timeText NOTIFY tick)
    Q_PROPERTY(QString label READ label NOTIFY tick)
    Q_PROPERTY(bool warning READ warning NOTIFY tick)
    Q_PROPERTY(int sessionsDone READ sessionsDone NOTIFY tick)
    Q_PROPERTY(QString task READ task NOTIFY tick)
    Q_PROPERTY(QVariantMap card READ card NOTIFY stateChanged)
    Q_PROPERTY(bool overlayVisible READ overlayVisible NOTIFY overlayChanged)
    Q_PROPERTY(bool graceActive READ graceActive NOTIFY tick)
    Q_PROPERTY(int graceLeft READ graceLeft NOTIFY tick)
    Q_PROPERTY(int autoCountdown READ autoCountdown NOTIFY tick)
    Q_PROPERTY(bool canSkip READ canSkip NOTIFY tick)
    Q_PROPERTY(bool slotMode READ slotMode NOTIFY stateChanged)
    Q_PROPERTY(bool hardcoreActive READ hardcoreActive NOTIFY tick)
    Q_PROPERTY(QString hardcoreLeft READ hardcoreLeft NOTIFY tick)
    Q_PROPERTY(QString sleepLine READ sleepLine NOTIFY tick)
public:
    Pomodoro(SettingsMap *s, TimeSource *ts, SoundEngine *snd, InputLocker *lk, SysUtil *sys, Fun *fun, Stats *st, Tasks *tk, QObject *parent = nullptr);
    int state() const { return int(m_state); }
    bool paused() const { return m_paused; }
    double remaining() const;
    double total() const { return m_total; }
    double elapsedFrac() const;
    QString timeText() const;
    QString label() const;
    bool warning() const;
    int sessionsDone() const { return m_done; }
    QString task() const;
    QVariantMap card() const { return m_card; }
    bool overlayVisible() const { return m_overlay; }
    bool graceActive() const { return m_grace; }
    int graceLeft() const;
    int autoCountdown() const;
    bool canSkip() const;
    bool slotMode() const { return m_slotActive; }
    QString sleepLine() const;
    bool hardcoreActive() const { return m_s->hardcoreActive(); }
    QString hardcoreLeft() const;

    void setSlotRemaining(std::function<double()> f) { m_slotRem = std::move(f); }

    Q_INVOKABLE void startPause();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void abandon();                 // give up a focus session (wilts the tree)
    Q_INVOKABLE void skipBreak();
    Q_INVOKABLE void typedText(const QString &t);
    Q_INVOKABLE bool canQuit() const { return m_state != Break && m_state != Sleep && !m_grace && !hardcoreActive(); }
    Q_INVOKABLE bool startHardcoreDay(int workMin, int breakSec, bool sleepOn, const QString &sleepTime, const QString &wakeTime, int hours);
    Q_INVOKABLE bool quitNeedsConfirm() const { return m_state == Focus; }
    Q_INVOKABLE void shutdownNow();
    Q_INVOKABLE void beginSlot(const QString &title, int focusMin, int breakSec);
    Q_INVOKABLE void endSlot();
    void shutdown();                            // app is closing: release all locks

signals:
    void tick();
    void stateChanged();
    void overlayChanged();
    void toast(const QString &title, const QString &text);

private:
    enum St { Idle = 0, Focus = 1, Break = 2, Sleep = 3 };
    void logic();
    void startFocus();
    void finishFocus(bool slotCut = false);
    void startBreak(double sec);
    void endBreak();
    void goIdle();
    void enterSleep(); void exitSleep();
    void startGrace(); void endGrace();
    void feed(QChar c);
    void lockNow(bool full);
    void unlockNow();
    void setOverlay(bool on);
    bool inSleepWindow(const QDateTime &now) const;
    int secsUntil(const QString &hhmm, const QDateTime &now) const;
    void changed() { emit stateChanged(); emit tick(); }

    SettingsMap *m_s; TimeSource *m_ts; SoundEngine *m_snd; InputLocker *m_lk; SysUtil *m_sys; Fun *m_fun; Stats *m_st; Tasks *m_tk;
    QTimer m_timer;
    QElapsedTimer m_mono;
    St m_state = Idle;
    bool m_paused = false, m_overlay = false, m_grace = false, m_graceUsed = false;
    double m_total = 1, m_remaining = 0, m_focusElapsed = 0;
    qint64 m_deadline = 0, m_lastMono = 0, m_autoDeadline = 0, m_graceDeadline = 0, m_lastKill = 0;
    int m_done = 0, m_warned = 0, m_sleepWarned = 0, m_graceBeep = -1;
    QString m_typed;
    QVariantMap m_card;
    bool m_slotActive = false;
    QString m_slotTask;
    int m_slotFocusMin = 0, m_slotBreakSec = 0;
    std::function<double()> m_slotRem;
    QDateTime m_lastNow;
    bool m_hcWas = false;
};
