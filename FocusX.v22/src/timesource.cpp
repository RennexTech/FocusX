#include "timesource.h"
#include <QHostInfo>
#include <QtEndian>
#include <QLocale>

TimeSource::TimeSource(SettingsMap *s, QObject *parent) : QObject(parent), m_s(s) {
    connect(&m_sock, &QUdpSocket::readyRead, this, &TimeSource::onReady);
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (m_state != 1) { m_state = 2; emit ntpChanged(); }
    });
    m_again.setInterval(15 * 60 * 1000);
    connect(&m_again, &QTimer::timeout, this, &TimeSource::resync);
    m_again.start();
    connect(s, &SettingsMap::keyChanged, this, [this](const QString &k) {
        if (k == "useNtp" || k == "ntpServer") resync();
    });
    QTimer::singleShot(300, this, &TimeSource::resync);
}

QDateTime TimeSource::now() const {
    qint64 ms = QDateTime::currentMSecsSinceEpoch();
    if (m_s->b("useNtp") && m_state == 1) ms += m_offsetMs;
    ms += qint64(m_s->d("manualOffsetMin") * 60000.0);
    return QDateTime::fromMSecsSinceEpoch(ms);
}

double TimeSource::msOfDay() const { return now().time().msecsSinceStartOfDay(); }
int TimeSource::weekday() const { return now().date().dayOfWeek() - 1; }

QString TimeSource::timeText(bool seconds, bool h24) const {
    const QTime t = now().time();
    if (h24) return t.toString(seconds ? "HH:mm:ss" : "HH:mm");
    return t.toString(seconds ? "h:mm:ss AP" : "h:mm AP");
}
QString TimeSource::dateText() const { return QLocale().toString(now().date(), "ddd d MMM"); }
QString TimeSource::dayName(int d) const { return QLocale().dayName(qBound(0, d, 6) + 1, QLocale::ShortFormat); }

QString TimeSource::ntpLabel() const {
    if (!m_s->b("useNtp")) return QStringLiteral("system clock");
    if (m_state == 1) return QStringLiteral("NTP synced (%1 ms)").arg(m_offsetMs);
    if (m_state == 2) return QStringLiteral("NTP unreachable - system clock");
    return QStringLiteral("syncing...");
}

void TimeSource::resync() {
    if (!m_s->b("useNtp")) { m_state = 0; m_offsetMs = 0; emit ntpChanged(); return; }
    QHostInfo::lookupHost(m_s->s("ntpServer"), this, [this](const QHostInfo &info) {
        if (info.error() != QHostInfo::NoError || info.addresses().isEmpty()) {
            if (m_state != 1) { m_state = 2; emit ntpChanged(); }
            return;
        }
        QByteArray pkt(48, 0);
        pkt[0] = char(0x1B);
        m_t0 = QDateTime::currentMSecsSinceEpoch();
        m_sock.writeDatagram(pkt, info.addresses().first(), 123);
        m_timeout.start(6000);
    });
}

void TimeSource::onReady() {
    while (m_sock.hasPendingDatagrams()) {
        QByteArray d;
        d.resize(int(m_sock.pendingDatagramSize()));
        m_sock.readDatagram(d.data(), d.size());
        if (d.size() < 48) continue;
        const quint32 secs = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(d.constData()) + 40);
        const quint32 frac = qFromBigEndian<quint32>(reinterpret_cast<const uchar *>(d.constData()) + 44);
        if (secs == 0) continue;
        const qint64 serverMs = (qint64(secs) - 2208988800LL) * 1000 + qint64(frac) * 1000 / 4294967296LL;
        const qint64 t1 = QDateTime::currentMSecsSinceEpoch();
        const qint64 off = serverMs - (m_t0 + t1) / 2;
        if (qAbs(off) < 86400000LL * 2) {
            m_offsetMs = off;
            m_state = 1;
            m_timeout.stop();
            emit ntpChanged();
        }
    }
}
