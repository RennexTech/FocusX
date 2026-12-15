#pragma once
#include <QQmlPropertyMap>
#include <QSettings>
#include <QVariantMap>

// Every setting lives here. QML reads/writes it as `settings.someKey`, C++ uses b()/i()/s()/d().
class SettingsMap : public QQmlPropertyMap {
    Q_OBJECT
public:
    explicit SettingsMap(QObject *parent = nullptr);

    int i(const char *k) const { return value(QLatin1String(k)).toInt(); }
    bool b(const char *k) const { return value(QLatin1String(k)).toBool(); }
    QString s(const char *k) const { return value(QLatin1String(k)).toString(); }
    double d(const char *k) const { return value(QLatin1String(k)).toDouble(); }
    void put(const QString &key, const QVariant &v);

    Q_INVOKABLE void applyMode(const QString &mode);   // "hardcore" | "chill" | "zen"
    Q_INVOKABLE void resetDefaults();
    Q_INVOKABLE void applyPreset(int workMin, int breakSec);
    QString configPath() const { return m_qs.fileName(); }

signals:
    void keyChanged(const QString &key);

protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;

private:
    QVariant coerce(const QString &key, const QVariant &v) const;
    void persist(const QString &key, const QVariant &v);
    QSettings m_qs;
    QVariantMap m_def;
    bool m_applying = false;
};
