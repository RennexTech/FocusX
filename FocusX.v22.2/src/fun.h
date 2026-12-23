#pragma once
#include <QObject>
#include <QVariantMap>

class Fun : public QObject {
    Q_OBJECT
public:
    explicit Fun(QObject *parent = nullptr) : QObject(parent) {}
    Q_INVOKABLE QString joke() const;
    Q_INVOKABLE QString tip() const;
    Q_INVOKABLE QString line() const;     // big break-screen line
    Q_INVOKABLE QString quote() const;
    Q_INVOKABLE QVariantMap meme() const; // {kind, a, b, c, d}
    Q_INVOKABLE QString duck(const QString &bug) const;
    Q_INVOKABLE int jokeCount() const;
    Q_INVOKABLE int memeCount() const;
};
