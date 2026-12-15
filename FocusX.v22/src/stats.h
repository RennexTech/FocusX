#pragma once
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QDate>

class Stats : public QObject {
    Q_OBJECT
    Q_PROPERTY(int rev READ rev NOTIFY changed)
public:
    explicit Stats(const QString &dir, QObject *parent = nullptr);
    int rev() const { return m_rev; }
    void record(const QString &task, double minutes, bool ok);

    Q_INVOKABLE QVariantMap today() const;       // minutes, sessions, voids
    Q_INVOKABLE QVariantList week() const;       // 7 x {label, minutes}
    Q_INVOKABLE QVariantList heatmap(int weeks) const; // cells {col,row,minutes,date}
    Q_INVOKABLE QVariantMap totals() const;
    Q_INVOKABLE int streak() const;
    Q_INVOKABLE int bestStreak() const;
    Q_INVOKABLE QVariantList topTasks(int n) const;
    Q_INVOKABLE QVariantList garden(int n) const;
    Q_INVOKABLE QVariantMap level() const;
    Q_INVOKABLE QVariantList achievements() const;
    Q_INVOKABLE QString exportAs(const QString &format);  // csv | json | md
    Q_INVOKABLE void clearAll();
signals:
    void changed();
    void achievementUnlocked(const QString &name);
private:
    struct S { qint64 t; QString task; double min; bool ok; };
    void load(); void save();
    QSet<QString> unlockedIds() const;
    QString m_dir, m_file;
    QVector<S> m_s;
    int m_rev = 0;
};
