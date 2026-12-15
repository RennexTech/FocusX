#pragma once
#include <QObject>
#include <QMap>
#include <QTimer>
#include <QElapsedTimer>
#include <QVariantList>
#include <QVariantMap>
#include "settingsmap.h"
#include "timesource.h"

// Weekly grid: rows = days, columns = time slots. Each cell is an activity.
// Runner: "clock" follows the wall clock, "sequence" plays today's cells back to back from now.
class Timetable : public QObject {
    Q_OBJECT
    Q_PROPERTY(int rev READ rev NOTIFY changed)
    Q_PROPERTY(QVariantList timeSlots READ timeSlots NOTIFY changed)
    Q_PROPERTY(bool running READ running NOTIFY runChanged)
    Q_PROPERTY(int activeDay READ activeDay NOTIFY progressChanged)
    Q_PROPERTY(int activeSlot READ activeSlot NOTIFY progressChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString activeTitle READ activeTitle NOTIFY progressChanged)
    Q_PROPERTY(QString remainingText READ remainingText NOTIFY progressChanged)
    Q_PROPERTY(QString nextText READ nextText NOTIFY progressChanged)
    Q_PROPERTY(QString message READ message NOTIFY runChanged)
public:
    Timetable(SettingsMap *s, TimeSource *ts, const QString &dir, QObject *parent = nullptr);
    int rev() const { return m_rev; }
    QVariantList timeSlots() const;
    bool running() const { return m_running; }
    int activeDay() const { return m_activeDay; }
    int activeSlot() const { return m_activeSlot; }
    double progress() const { return m_progress; }
    QString activeTitle() const;
    QString remainingText() const;
    QString nextText() const;
    QString message() const { return m_msg; }
    double remainingSec() const { return m_remaining; }

    Q_INVOKABLE QVariantMap cell(int day, int slot) const;
    Q_INVOKABLE void setCell(int day, int slot, const QVariantMap &c);
    Q_INVOKABLE void clearCell(int day, int slot);
    Q_INVOKABLE int addSlot(const QString &start, const QString &end);
    Q_INVOKABLE void editSlot(int i, const QString &start, const QString &end);
    Q_INVOKABLE void removeSlot(int i);
    Q_INVOKABLE void copyDay(int from, int to);
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE QStringList presets() const;
    Q_INVOKABLE void loadPreset(const QString &name);
    Q_INVOKABLE QStringList palette() const;
    Q_INVOKABLE int cellState(int day, int slot) const;     // 0 idle, 1 active, 2 done (today)
    Q_INVOKABLE double cellProgress(int day, int slot) const;
    Q_INVOKABLE QString exportJson();
    Q_INVOKABLE bool importJson(const QString &path);
    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();

signals:
    void changed();
    void runChanged();
    void progressChanged();
    void slotStarted(const QString &title, int focusMin, int breakSec);
    void slotEnded();

private:
    struct Slot { int s, e; };
    struct Cell { QString title, color, notes; int focus = 0, brk = 0; };
    static int parseHM(const QString &t);
    static QString hm(int m);
    void sortSlots();
    void load(); void save();
    void touch();
    void tick();
    void beginSeqSlot();
    void setActive(int day, int slot, double total, double remaining);
    QVector<Slot> m_slots;
    QMap<int, Cell> m_cells;   // day*1000 + slot
    SettingsMap *m_s; TimeSource *m_ts;
    QString m_file, m_msg;
    int m_rev = 0;
    bool m_running = false;
    QTimer m_timer;
    int m_activeDay = -1, m_activeSlot = -1;
    double m_progress = 0, m_remaining = 0, m_total = 0;
    QVector<int> m_seq; int m_seqPos = 0; int m_seqDay = 0;
    QElapsedTimer m_seqClock;
    QSet<int> m_doneKeys;
};
