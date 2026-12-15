#include "tasks.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

Tasks::Tasks(const QString &dir, QObject *parent) : QObject(parent), m_file(dir + "/tasks.json") { load(); }

QVariantList Tasks::items() const {
    QVariantList l;
    for (const T &t : m_t) l << QVariantMap{{"text", t.text}, {"est", t.est}, {"pomos", t.pomos}, {"done", t.done}};
    return l;
}
QString Tasks::activeText() const { return (m_active >= 0 && m_active < m_t.size()) ? m_t[m_active].text : QString(); }

void Tasks::add(const QString &text, int est) {
    const QString s = text.trimmed();
    if (s.isEmpty()) return;
    T t; t.text = s; t.est = est;
    m_t.push_back(t);
    if (m_active < 0) m_active = m_t.size() - 1;
    save();
}
void Tasks::remove(int i) {
    if (i < 0 || i >= m_t.size()) return;
    m_t.remove(i);
    if (m_active == i) m_active = -1; else if (m_active > i) --m_active;
    save();
}
void Tasks::toggleDone(int i) {
    if (i < 0 || i >= m_t.size()) return;
    m_t[i].done = !m_t[i].done;
    if (m_t[i].done && m_active == i) m_active = -1;
    save();
}
void Tasks::setActive(int i) { m_active = (i >= 0 && i < m_t.size()) ? i : -1; save(); }
void Tasks::setActiveText(const QString &text) {
    const QString s = text.trimmed();
    if (s == activeText()) return;
    if (s.isEmpty()) { m_active = -1; save(); return; }
    for (int i = 0; i < m_t.size(); ++i)
        if (!m_t[i].done && m_t[i].text == s) { m_active = i; save(); return; }
    T t; t.text = s;
    m_t.push_back(t);
    m_active = m_t.size() - 1;
    save();
}
void Tasks::clearDone() {
    const QString a = activeText();
    for (int i = m_t.size() - 1; i >= 0; --i) if (m_t[i].done) m_t.remove(i);
    m_active = -1;
    for (int i = 0; i < m_t.size(); ++i) if (m_t[i].text == a) m_active = i;
    save();
}
void Tasks::addPomo() { if (m_active >= 0 && m_active < m_t.size()) { m_t[m_active].pomos++; save(); } }

void Tasks::load() {
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    m_active = o["active"].toInt(-1);
    for (const QJsonValue &v : o["items"].toArray()) {
        const QJsonObject t = v.toObject();
        T x; x.text = t["text"].toString(); x.est = t["est"].toInt(); x.pomos = t["pomos"].toInt(); x.done = t["done"].toBool();
        m_t.push_back(x);
    }
    if (m_active >= m_t.size()) m_active = -1;
}
void Tasks::save() {
    QJsonArray a;
    for (const T &t : m_t) a.append(QJsonObject{{"text", t.text}, {"est", t.est}, {"pomos", t.pomos}, {"done", t.done}});
    QFile f(m_file);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QJsonDocument(QJsonObject{{"active", m_active}, {"items", a}}).toJson());
    ++m_rev;
    emit changed();
}
