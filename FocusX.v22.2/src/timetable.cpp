#include "timetable.h"
#include <QFile>
#include <QUrl>
#include <QRegularExpression>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

static const double kSpeed = qEnvironmentVariable("FOCUSX_SPEEDUP", "1").toDouble();

Timetable::Timetable(SettingsMap *s, TimeSource *ts, const QString &dir, QObject *parent)
    : QObject(parent), m_s(s), m_ts(ts), m_file(dir + "/timetable.json") {
    m_timer.setInterval(500);
    connect(&m_timer, &QTimer::timeout, this, &Timetable::tick);
    load();
    if (m_slots.isEmpty()) loadPreset("Backend Grind");
}

int Timetable::parseHM(const QString &t) {
    const QStringList p = t.trimmed().split(QRegularExpression("[:.hH]"));
    if (p.size() < 2) return -1;
    bool a = false, b = false;
    const int h = p[0].toInt(&a), m = p[1].left(2).toInt(&b);
    if (!a || !b || h < 0 || h > 24 || m < 0 || m > 59) return -1;
    return qMin(h * 60 + m, 1440);
}
QString Timetable::hm(int m) { return QStringLiteral("%1:%2").arg(m / 60, 2, 10, QChar('0')).arg(m % 60, 2, 10, QChar('0')); }

QVariantList Timetable::timeSlots() const {
    QVariantList l;
    for (const Slot &s : m_slots)
        l << QVariantMap{{"start", hm(s.s)}, {"end", hm(s.e)}, {"startMin", s.s}, {"endMin", s.e}, {"label", hm(s.s) + " - " + hm(s.e)}};
    return l;
}

QVariantMap Timetable::cell(int day, int slot) const {
    const auto it = m_cells.constFind(day * 1000 + slot);
    if (it == m_cells.cend()) return {{"empty", true}, {"title", ""}, {"color", ""}, {"focusMin", 0}, {"breakSec", 0}, {"notes", ""}};
    return {{"empty", it->title.isEmpty()}, {"title", it->title}, {"color", it->color}, {"focusMin", it->focus}, {"breakSec", it->brk}, {"notes", it->notes}};
}

void Timetable::setCell(int day, int slot, const QVariantMap &c) {
    if (slot < 0 || slot >= m_slots.size() || day < 0 || day > 6) return;
    Cell x;
    x.title = c["title"].toString().trimmed();
    x.color = c["color"].toString();
    x.focus = qBound(0, c["focusMin"].toInt(), 240);
    x.brk = qBound(0, c["breakSec"].toInt(), 3600);
    x.notes = c["notes"].toString();
    if (x.title.isEmpty()) m_cells.remove(day * 1000 + slot);
    else m_cells[day * 1000 + slot] = x;
    touch();
}
void Timetable::clearCell(int day, int slot) { m_cells.remove(day * 1000 + slot); touch(); }

int Timetable::addSlot(const QString &start, const QString &end) {
    int a = parseHM(start), b = parseHM(end);
    if (a < 0 || b < 0 || b <= a) { a = 9 * 60; b = 10 * 60; if (!m_slots.isEmpty()) { a = m_slots.last().e; b = qMin(1440, a + 60); } }
    m_slots.push_back({a, b});
    sortSlots();
    touch();
    for (int i = 0; i < m_slots.size(); ++i) if (m_slots[i].s == a && m_slots[i].e == b) return i;
    return 0;
}
void Timetable::editSlot(int i, const QString &start, const QString &end) {
    const int a = parseHM(start), b = parseHM(end);
    if (i < 0 || i >= m_slots.size() || a < 0 || b <= a) return;
    m_slots[i] = {a, b};
    sortSlots();
    touch();
}
void Timetable::removeSlot(int i) {
    if (i < 0 || i >= m_slots.size()) return;
    QMap<int, Cell> n;
    for (auto it = m_cells.cbegin(); it != m_cells.cend(); ++it) {
        const int d = it.key() / 1000, s = it.key() % 1000;
        if (s == i) continue;
        n[d * 1000 + (s > i ? s - 1 : s)] = it.value();
    }
    m_cells = n;
    m_slots.remove(i);
    touch();
}
void Timetable::sortSlots() {
    QVector<int> idx(m_slots.size());
    for (int i = 0; i < idx.size(); ++i) idx[i] = i;
    std::stable_sort(idx.begin(), idx.end(), [this](int a, int b) { return m_slots[a].s < m_slots[b].s; });
    QVector<int> where(idx.size());   // old index -> new index
    QVector<Slot> ns;
    for (int n = 0; n < idx.size(); ++n) { where[idx[n]] = n; ns << m_slots[idx[n]]; }
    QMap<int, Cell> nc;
    for (auto it = m_cells.cbegin(); it != m_cells.cend(); ++it) nc[(it.key() / 1000) * 1000 + where.value(it.key() % 1000)] = it.value();
    m_slots = ns; m_cells = nc;
}
void Timetable::copyDay(int from, int to) {
    if (from == to) return;
    for (int s = 0; s < m_slots.size(); ++s) {
        if (m_cells.contains(from * 1000 + s)) m_cells[to * 1000 + s] = m_cells[from * 1000 + s];
        else m_cells.remove(to * 1000 + s);
    }
    touch();
}
void Timetable::clearAll() { m_cells.clear(); touch(); }

QStringList Timetable::palette() const {
    return {"#2979FF", "#00B0FF", "#00BFA5", "#00C853", "#7C4DFF", "#AA00FF", "#D81B60", "#E53935", "#546E7A", "#EEEEEE"};
}

QStringList Timetable::presets() const { return {"Backend Grind", "CS Student", "Deep Work 4h", "Frontend Month", "Blank"}; }

void Timetable::loadPreset(const QString &name) {
    stop();
    m_slots.clear(); m_cells.clear();
    auto S = [&](const char *a, const char *b) { m_slots.push_back({parseHM(a), parseHM(b)}); };
    auto C = [&](int d, int s, const char *t, const char *col, int f = 0, int b = 0) { Cell c; c.title = t; c.color = col; c.focus = f; c.brk = b; m_cells[d * 1000 + s] = c; };
    if (name == "Backend Grind") {
        S("08:00", "09:20"); S("09:30", "10:50"); S("11:20", "12:30"); S("14:00", "15:30"); S("16:00", "17:30");
        const char *t[5][5] = {{"Django ORM", "Linux CLI", "Networking", "Assembly language", "Portfolio / GitHub"},
                               {"Django ORM", "Assembly language", "Networking", "Linux CLI", "Django views"},
                               {"Django REST", "Linux CLI", "Django ORM", "Assembly language", "Portfolio / GitHub"},
                               {"Networking", "Django ORM", "Assembly language", "Linux CLI", "LeetCode"},
                               {"Django ORM", "Networking", "Review week", "Assembly language", "Side project"}};
        const char *col[] = {"#2979FF", "#00C853", "#7C4DFF", "#D81B60", "#00B0FF"};
        for (int d = 0; d < 5; ++d) for (int s = 0; s < 5; ++s) C(d, s, t[d][s], col[s], 0, 0);
        C(5, 1, "Free build time", "#00BFA5");
    } else if (name == "CS Student") {
        S("08:00", "09:30"); S("09:45", "11:15"); S("12:00", "13:30"); S("14:00", "15:30"); S("19:00", "20:30");
        for (int d = 0; d < 5; ++d) { C(d, 0, "Lecture", "#546E7A"); C(d, 1, d % 2 ? "Lab" : "Lecture", "#546E7A"); C(d, 2, "Study block", "#2979FF"); C(d, 3, "Assignments", "#7C4DFF"); C(d, 4, "Side project", "#00C853"); }
        C(5, 2, "Revision", "#2979FF"); C(5, 3, "Project", "#00C853");
    } else if (name == "Deep Work 4h") {
        S("09:00", "10:30"); S("10:45", "12:15"); S("13:30", "15:00");
        for (int d = 0; d < 5; ++d) { C(d, 0, "Deep work A", "#2979FF", 45, 120); C(d, 1, "Deep work B", "#7C4DFF", 45, 120); C(d, 2, "Shallow work + email", "#546E7A", 25, 60); }
    } else if (name == "Frontend Month") {
        S("09:00", "10:30"); S("11:00", "12:30"); S("15:00", "17:00");
        for (int d = 0; d < 6; ++d) { C(d, 0, "HTML structure", "#00B0FF"); C(d, 1, "CSS layout", "#AA00FF"); C(d, 2, "Build a UI clone", "#00C853"); }
    }
    touch();
}

int Timetable::cellState(int day, int slot) const {
    if (!m_running) return 0;
    if (day == m_activeDay && slot == m_activeSlot) return 1;
    return m_doneKeys.contains(day * 1000 + slot) ? 2 : 0;
}
double Timetable::cellProgress(int day, int slot) const {
    const int st = cellState(day, slot);
    return st == 1 ? m_progress : st == 2 ? 1.0 : 0.0;
}

QString Timetable::activeTitle() const { return m_activeSlot >= 0 ? m_cells.value(m_activeDay * 1000 + m_activeSlot).title : QString(); }
QString Timetable::remainingText() const {
    if (m_activeSlot < 0) return QString();
    const int s = qMax(0, int(m_remaining));
    return s >= 3600 ? QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'))
                     : QStringLiteral("%1:%2").arg(s / 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
}
QString Timetable::nextText() const {
    if (!m_running) return QString();
    const int day = m_activeDay >= 0 ? m_activeDay : m_ts->weekday();
    const int from = m_activeSlot >= 0 ? m_activeSlot + 1 : 0;
    const int nowMin = m_ts->minuteOfDay();
    for (int s = from; s < m_slots.size(); ++s) {
        const Cell c = m_cells.value(day * 1000 + s);
        if (c.title.isEmpty()) continue;
        if (m_activeSlot < 0 && m_slots[s].s <= nowMin && m_s->s("ttMode") == "clock") continue;
        return c.title + "  (" + hm(m_slots[s].s) + ")";
    }
    return QString();
}

void Timetable::setActive(int day, int slot, double total, double remaining) {
    m_activeDay = day; m_activeSlot = slot; m_total = total; m_remaining = remaining;
    m_progress = (slot >= 0 && total > 0) ? qBound(0.0, 1.0 - remaining / total, 1.0) : 0.0;
    emit progressChanged();
}

void Timetable::start() {
    if (m_running) return;
    m_doneKeys.clear();
    m_msg.clear();
    m_running = true;
    m_activeDay = m_activeSlot = -1;
    if (m_s->s("ttMode") == "sequence") {
        m_seq.clear();
        m_seqDay = m_ts->weekday();
        const int nowMin = m_ts->minuteOfDay();
        for (int s = 0; s < m_slots.size(); ++s)
            if (!m_cells.value(m_seqDay * 1000 + s).title.isEmpty() && m_slots[s].e > nowMin) m_seq << s;
        if (m_seq.isEmpty()) { m_running = false; m_msg = "Nothing left on today's row to run."; emit runChanged(); return; }
        m_seqPos = 0;
        beginSeqSlot();
    }
    m_timer.start();
    emit runChanged();
    tick();
}

void Timetable::stop() {
    if (!m_running) return;
    m_running = false;
    m_timer.stop();
    const bool was = m_activeSlot >= 0;
    setActive(-1, -1, 0, 0);
    m_doneKeys.clear();
    emit runChanged();
    if (was) emit slotEnded();
}

void Timetable::beginSeqSlot() {
    const int s = m_seq.value(m_seqPos);
    const Cell c = m_cells.value(m_seqDay * 1000 + s);
    const double total = (m_slots[s].e - m_slots[s].s) * 60.0;
    m_seqClock.restart();
    setActive(m_seqDay, s, total, total);
    emit slotStarted(c.title, c.focus, c.brk);
}

void Timetable::tick() {
    if (!m_running) return;
    if (m_s->s("ttMode") == "sequence") {
        if (m_activeSlot < 0) return;
        const double el = m_seqClock.elapsed() * kSpeed / 1000.0;
        if (el >= m_total) {
            m_doneKeys.insert(m_activeDay * 1000 + m_activeSlot);
            emit slotEnded();
            if (++m_seqPos >= m_seq.size()) {
                m_running = false; m_timer.stop();
                setActive(-1, -1, 0, 0);
                m_msg = "Timetable finished. Nice work!";
                emit runChanged();
                return;
            }
            beginSeqSlot();
            return;
        }
        setActive(m_activeDay, m_activeSlot, m_total, m_total - el);
        return;
    }
    // clock mode
    const int day = m_ts->weekday();
    const double secs = m_ts->secOfDay();
    int found = -1;
    for (int s = 0; s < m_slots.size(); ++s) {
        if (m_cells.value(day * 1000 + s).title.isEmpty()) continue;
        if (secs >= m_slots[s].s * 60.0 && secs < m_slots[s].e * 60.0) { found = s; break; }
    }
    if (found != m_activeSlot || (found >= 0 && day != m_activeDay)) {
        if (m_activeSlot >= 0) { m_doneKeys.insert(m_activeDay * 1000 + m_activeSlot); emit slotEnded(); }
        if (found >= 0) {
            const Cell c = m_cells.value(day * 1000 + found);
            setActive(day, found, (m_slots[found].e - m_slots[found].s) * 60.0, m_slots[found].e * 60.0 - secs);
            emit slotStarted(c.title, c.focus, c.brk);
        } else setActive(-1, -1, 0, 0);
        // mark earlier slots of today as done
        for (int s = 0; s < m_slots.size(); ++s)
            if (!m_cells.value(day * 1000 + s).title.isEmpty() && m_slots[s].e * 60.0 <= secs) m_doneKeys.insert(day * 1000 + s);
    }
    if (found >= 0) setActive(day, found, (m_slots[found].e - m_slots[found].s) * 60.0, m_slots[found].e * 60.0 - secs);
    else emit progressChanged();
}

void Timetable::touch() { ++m_rev; save(); emit changed(); }

QString Timetable::exportJson() {
    save();
    return m_file;
}

void Timetable::save() {
    QJsonArray sl, ce;
    for (const Slot &s : m_slots) sl.append(QJsonObject{{"s", hm(s.s)}, {"e", hm(s.e)}});
    for (auto it = m_cells.cbegin(); it != m_cells.cend(); ++it)
        ce.append(QJsonObject{{"d", it.key() / 1000}, {"s", it.key() % 1000}, {"title", it->title}, {"color", it->color},
                              {"focus", it->focus}, {"break", it->brk}, {"notes", it->notes}});
    QFile f(m_file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QJsonDocument(QJsonObject{{"slots", sl}, {"cells", ce}}).toJson());
}

bool Timetable::importJson(const QString &path) {
    const QUrl u(path);
    const QString p = u.isLocalFile() ? u.toLocalFile() : path;
    QFile f(p);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    if (!o.contains("slots")) return false;
    stop();
    m_slots.clear(); m_cells.clear();
    for (const QJsonValue &v : o["slots"].toArray()) m_slots.push_back({parseHM(v["s"].toString()), parseHM(v["e"].toString())});
    for (const QJsonValue &v : o["cells"].toArray()) {
        Cell c; c.title = v["title"].toString(); c.color = v["color"].toString(); c.focus = v["focus"].toInt(); c.brk = v["break"].toInt(); c.notes = v["notes"].toString();
        m_cells[v["d"].toInt() * 1000 + v["s"].toInt()] = c;
    }
    touch();
    return true;
}

void Timetable::load() {
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    for (const QJsonValue &v : o["slots"].toArray()) m_slots.push_back({parseHM(v["s"].toString()), parseHM(v["e"].toString())});
    for (const QJsonValue &v : o["cells"].toArray()) {
        Cell c; c.title = v["title"].toString(); c.color = v["color"].toString(); c.focus = v["focus"].toInt(); c.brk = v["break"].toInt(); c.notes = v["notes"].toString();
        m_cells[v["d"].toInt() * 1000 + v["s"].toInt()] = c;
    }
}
