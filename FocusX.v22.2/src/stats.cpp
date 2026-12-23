#include "stats.h"
#include <QFile>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>
#include <QMap>
#include <QtMath>
#include <algorithm>

Stats::Stats(const QString &dir, QObject *parent) : QObject(parent), m_dir(dir), m_file(dir + "/history.json") { load(); }

void Stats::load() {
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly)) return;
    for (const QJsonValue &v : QJsonDocument::fromJson(f.readAll()).array()) {
        const QJsonObject o = v.toObject();
        m_s.push_back({qint64(o["t"].toDouble()), o["task"].toString(), o["min"].toDouble(), o["ok"].toBool()});
    }
}
void Stats::save() {
    QJsonArray a;
    for (const S &s : m_s) a.append(QJsonObject{{"t", double(s.t)}, {"task", s.task}, {"min", s.min}, {"ok", s.ok}});
    QFile f(m_file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QJsonDocument(a).toJson(QJsonDocument::Compact));
}

QSet<QString> Stats::unlockedIds() const {
    QSet<QString> r;
    for (const QVariant &v : achievements()) { const QVariantMap m = v.toMap(); if (m["unlocked"].toBool()) r.insert(m["id"].toString()); }
    return r;
}

void Stats::record(const QString &task, double minutes, bool ok) {
    const QSet<QString> before = unlockedIds();
    m_s.push_back({QDateTime::currentSecsSinceEpoch(), task, minutes, ok});
    save();
    ++m_rev;
    emit changed();
    for (const QVariant &v : achievements()) {
        const QVariantMap m = v.toMap();
        if (m["unlocked"].toBool() && !before.contains(m["id"].toString()))
            emit achievementUnlocked(m["icon"].toString() + " " + m["name"].toString());
    }
}

static QDate dayOf(qint64 t) { return QDateTime::fromSecsSinceEpoch(t).date(); }

QVariantMap Stats::today() const {
    double min = 0; int n = 0, v = 0;
    const QDate d = QDate::currentDate();
    for (const S &s : m_s) if (dayOf(s.t) == d) { if (s.ok) { min += s.min; ++n; } else ++v; }
    return {{"minutes", qRound(min)}, {"sessions", n}, {"voids", v}};
}

QVariantList Stats::week() const {
    QVariantList l;
    const QDate d = QDate::currentDate();
    for (int i = 6; i >= 0; --i) {
        const QDate x = d.addDays(-i);
        double m = 0;
        for (const S &s : m_s) if (s.ok && dayOf(s.t) == x) m += s.min;
        l << QVariantMap{{"label", x.toString("ddd")}, {"minutes", qRound(m)}, {"today", i == 0}};
    }
    return l;
}

QVariantList Stats::heatmap(int weeks) const {
    QMap<QDate, double> per;
    for (const S &s : m_s) if (s.ok) per[dayOf(s.t)] += s.min;
    const QDate today = QDate::currentDate();
    const QDate start = today.addDays(-(weeks * 7 - 1) - (today.dayOfWeek() - 1) % 7 + (today.dayOfWeek() - 1));
    QVariantList l;
    QDate first = today.addDays(-(today.dayOfWeek() - 1) - (weeks - 1) * 7);   // Monday of the first column
    Q_UNUSED(start)
    for (int c = 0; c < weeks; ++c)
        for (int r = 0; r < 7; ++r) {
            const QDate d = first.addDays(c * 7 + r);
            l << QVariantMap{{"col", c}, {"row", r}, {"minutes", qRound(per.value(d))}, {"date", d.toString("ddd d MMM")}, {"future", d > today}};
        }
    return l;
}

QVariantMap Stats::totals() const {
    double min = 0; int n = 0, v = 0;
    for (const S &s : m_s) { if (s.ok) { min += s.min; ++n; } else ++v; }
    return {{"sessions", n}, {"voids", v}, {"minutes", qRound(min)}, {"hours", qRound(min / 6.0) / 10.0}};
}

static QList<QDate> activeDays(const QVector<qint64> &ts) {
    QSet<QDate> s;
    for (qint64 t : ts) s.insert(dayOf(t));
    QList<QDate> l = s.values();
    std::sort(l.begin(), l.end());
    return l;
}

int Stats::streak() const {
    QVector<qint64> ts;
    for (const S &s : m_s) if (s.ok) ts << s.t;
    const QList<QDate> d = activeDays(ts);
    QDate cur = QDate::currentDate();
    if (!d.contains(cur)) cur = cur.addDays(-1);   // today not done yet doesn't break the streak
    int n = 0;
    while (d.contains(cur)) { ++n; cur = cur.addDays(-1); }
    return n;
}
int Stats::bestStreak() const {
    QVector<qint64> ts;
    for (const S &s : m_s) if (s.ok) ts << s.t;
    const QList<QDate> d = activeDays(ts);
    int best = 0, run = 0;
    for (int i = 0; i < d.size(); ++i) {
        run = (i > 0 && d[i - 1].daysTo(d[i]) == 1) ? run + 1 : 1;
        best = qMax(best, run);
    }
    return best;
}

QVariantList Stats::topTasks(int n) const {
    QMap<QString, double> m;
    for (const S &s : m_s) if (s.ok) m[s.task.isEmpty() ? QStringLiteral("(no task)") : s.task] += s.min;
    QList<QPair<double, QString>> l;
    for (auto it = m.cbegin(); it != m.cend(); ++it) l.append({it.value(), it.key()});
    std::sort(l.begin(), l.end(), [](auto &a, auto &b) { return a.first > b.first; });
    QVariantList r;
    for (int i = 0; i < l.size() && i < n; ++i) r << QVariantMap{{"task", l[i].second}, {"minutes", qRound(l[i].first)}};
    return r;
}

QVariantList Stats::garden(int n) const {
    QVariantList r;
    for (int i = m_s.size() - 1; i >= 0 && r.size() < n; --i) {
        const S &s = m_s[i];
        QString icon = !s.ok ? QStringLiteral("\U0001F940") : s.min >= 90 ? QStringLiteral("\U0001F332") : s.min >= 45 ? QStringLiteral("\U0001F333")
                       : s.min >= 25 ? QStringLiteral("\U0001F33F") : QStringLiteral("\U0001F331");
        r << QVariantMap{{"icon", icon}, {"ok", s.ok}, {"task", s.task}, {"minutes", qRound(s.min)},
                         {"when", QDateTime::fromSecsSinceEpoch(s.t).toString("ddd d MMM HH:mm")}};
    }
    return r;
}

QVariantMap Stats::level() const {
    double xp = 0;
    for (const S &s : m_s) if (s.ok) xp += s.min;
    int lvl = int(qFloor(qSqrt(xp / 30.0))) + 1;
    const double cur = 30.0 * (lvl - 1) * (lvl - 1), next = 30.0 * lvl * lvl;
    static const char *titles[] = {"Rubber Duck", "Script Kiddie", "Junior Dev", "Bug Squasher", "Commit Machine",
                                   "Full-Stack Goblin", "Refactor Monk", "Kernel Whisperer", "Terminal Wizard", "Deep Work Legend"};
    return {{"level", lvl}, {"title", titles[qMin(lvl - 1, 9)]}, {"xp", qRound(xp)},
            {"into", qRound(xp - cur)}, {"need", qRound(next - cur)}, {"frac", (xp - cur) / (next - cur)}};
}

QVariantList Stats::achievements() const {
    int total = 0, bestDay = 0;
    bool night = false, early = false;
    QMap<QDate, int> perDay;
    for (const S &s : m_s) if (s.ok) {
        ++total;
        bestDay = qMax(bestDay, ++perDay[dayOf(s.t)]);
        const int h = QDateTime::fromSecsSinceEpoch(s.t).time().hour();
        if (h >= 22 || h < 4) night = true;
        if (h >= 4 && h < 7) early = true;
    }
    const int best = bestStreak();
    auto a = [](const char *id, const char *icon, const char *name, const char *desc, bool u) {
        return QVariantMap{{"id", id}, {"icon", QString::fromUtf8(icon)}, {"name", name}, {"desc", desc}, {"unlocked", u}};
    };
    return {
        a("first", "\U0001F331", "First Sprout", "Finish your first focus session", total >= 1),
        a("hat", "\U0001F3A9", "Hat Trick", "3 sessions in one day", bestDay >= 3),
        a("five", "\U0001F525", "On Fire", "5 sessions in one day", bestDay >= 5),
        a("eight", "\U0001F680", "Daily Goal Crusher", "8 sessions in one day", bestDay >= 8),
        a("s3", "\U0001F4C5", "3 Day Streak", "Focus 3 days in a row", best >= 3),
        a("s7", "\U0001F3C6", "Week Warrior", "Focus 7 days in a row", best >= 7),
        a("s30", "\U0001F451", "Monthly Monk", "Focus 30 days in a row", best >= 30),
        a("n25", "\u2B50", "25 Club", "25 sessions total", total >= 25),
        a("n100", "\U0001F4AF", "Centurion", "100 sessions total", total >= 100),
        a("owl", "\U0001F989", "Night Owl", "Finish a session after 10pm", night),
        a("bird", "\U0001F426", "Early Bird", "Finish a session between 4am and 7am", early),
    };
}

QString Stats::exportAs(const QString &format) {
    QDir().mkpath(m_dir + "/exports");
    const QString path = m_dir + "/exports/focusx-" + QDate::currentDate().toString("yyyyMMdd") + "." + format;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return QString();
    QString out;
    if (format == "csv") {
        out = "date,time,task,minutes,completed\n";
        for (const S &s : m_s) {
            const QDateTime d = QDateTime::fromSecsSinceEpoch(s.t);
            QString t = s.task; t.replace('"', "\"\"");
            out += d.toString("yyyy-MM-dd,HH:mm") + ",\"" + t + "\"," + QString::number(s.min, 'f', 1) + "," + (s.ok ? "yes" : "no") + "\n";
        }
    } else if (format == "json") {
        QJsonArray a;
        for (const S &s : m_s) a.append(QJsonObject{{"time", QDateTime::fromSecsSinceEpoch(s.t).toString(Qt::ISODate)}, {"task", s.task}, {"minutes", s.min}, {"completed", s.ok}});
        out = QString::fromUtf8(QJsonDocument(a).toJson());
    } else {
        const QVariantMap t = totals(), lv = level();
        out = "# FocusX report\n\n- Level " + QString::number(lv["level"].toInt()) + " (" + lv["title"].toString() + ")\n- Sessions: "
              + QString::number(t["sessions"].toInt()) + "\n- Focus hours: " + QString::number(t["hours"].toDouble()) + "\n- Streak: "
              + QString::number(streak()) + " days (best " + QString::number(bestStreak()) + ")\n\n## Top tasks\n\n";
        for (const QVariant &v : topTasks(10)) out += "- " + v.toMap()["task"].toString() + ": " + QString::number(v.toMap()["minutes"].toInt()) + " min\n";
        out += "\n## Log\n\n| When | Task | Min | Done |\n|---|---|---|---|\n";
        for (const S &s : m_s)
            out += "| " + QDateTime::fromSecsSinceEpoch(s.t).toString("yyyy-MM-dd HH:mm") + " | " + s.task + " | " + QString::number(s.min, 'f', 0) + " | " + (s.ok ? "yes" : "no") + " |\n";
    }
    f.write(out.toUtf8());
    return path;
}

void Stats::clearAll() {
    m_s.clear();
    save();
    ++m_rev;
    emit changed();
}
