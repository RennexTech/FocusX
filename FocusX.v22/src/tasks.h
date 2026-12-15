#pragma once
#include <QObject>
#include <QVariantList>

class Tasks : public QObject {
    Q_OBJECT
    Q_PROPERTY(int rev READ rev NOTIFY changed)
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    Q_PROPERTY(int active READ active NOTIFY changed)
    Q_PROPERTY(QString activeText READ activeText NOTIFY changed)
public:
    explicit Tasks(const QString &dir, QObject *parent = nullptr);
    int rev() const { return m_rev; }
    QVariantList items() const;
    int active() const { return m_active; }
    QString activeText() const;
    Q_INVOKABLE void add(const QString &text, int estimate = 0);
    Q_INVOKABLE void remove(int i);
    Q_INVOKABLE void toggleDone(int i);
    Q_INVOKABLE void setActive(int i);
    Q_INVOKABLE void setActiveText(const QString &text);   // quick "what are you shipping" box
    Q_INVOKABLE void clearDone();
    void addPomo();
signals:
    void changed();
private:
    struct T { QString text; int est = 0, pomos = 0; bool done = false; };
    void load(); void save();
    QString m_file;
    QVector<T> m_t;
    int m_active = -1, m_rev = 0;
};
