#pragma once
#include <QObject>
#include <QDateTime>
#include <QUdpSocket>
#include <QTimer>
#include "settingsmap.h"

// Corrected "now": system clock + NTP offset + manual offset.
class TimeSource : public QObject {
    Q_OBJECT
    Q_PROPERTY(int ntpState READ ntpState NOTIFY ntpChanged)   // 0 system clock, 1 NTP ok, 2 unreachable
    Q_PROPERTY(QString ntpLabel READ ntpLabel NOTIFY ntpChanged)
public:
    TimeSource(SettingsMap *s, QObject *parent = nullptr);
    QDateTime now() const;
    int ntpState() const { return m_state; }
    QString ntpLabel() const;

    Q_INVOKABLE double msOfDay() const;
    Q_INVOKABLE double secOfDay() const { return msOfDay() / 1000.0; }
    Q_INVOKABLE int minuteOfDay() const { return int(msOfDay() / 60000.0); }
    Q_INVOKABLE int weekday() const;                    // 0 = Monday ... 6 = Sunday
    Q_INVOKABLE QString timeText(bool seconds = true, bool h24 = true) const;
    Q_INVOKABLE QString dateText() const;
    Q_INVOKABLE QString dayName(int d) const;
    Q_INVOKABLE void resync();

signals:
    void ntpChanged();

private:
    void onReady();
    SettingsMap *m_s;
    QUdpSocket m_sock;
    QTimer m_timeout, m_again;
    qint64 m_t0 = 0, m_offsetMs = 0;
    int m_state = 0;
};
