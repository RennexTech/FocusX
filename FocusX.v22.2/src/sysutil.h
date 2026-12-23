#pragma once
#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <QAbstractNativeEventFilter>

class SysUtil : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString platform READ platform CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString dataDir READ dataDir CONSTANT)
    Q_PROPERTY(QString configPath READ configPath WRITE setConfigPath NOTIFY configPathChanged)
public:
    explicit SysUtil(QObject *parent = nullptr);
    QString platform() const;
    QString version() const { return QStringLiteral("23.1"); }
    QString dataDir() const;
    QString configPath() const { return m_cfg; }
    void setConfigPath(const QString &p) { m_cfg = p; emit configPathChanged(); }

    Q_INVOKABLE void setAutostart(bool on);
    Q_INVOKABLE bool shutdownPc();
    Q_INVOKABLE void killTaskMgr();
    Q_INVOKABLE void killProcesses(const QStringList &names);
    Q_INVOKABLE void runHook(const QString &cmd, const QString &event, const QString &task, int minutes);
    Q_INVOKABLE void openPath(const QString &path);
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE QString readFileText(const QString &path);
signals:
    void configPathChanged();
private:
    QString m_cfg;
};

// Windows global hotkeys: Ctrl+Alt+F6..F9
class HotkeyFilter : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit HotkeyFilter(QObject *parent = nullptr);
    ~HotkeyFilter() override;
    void setEnabled(bool on);
    bool nativeEventFilter(const QByteArray &type, void *msg, qintptr *result) override;
signals:
    void hotkey(int id);   // 6 = start/pause, 7 = float timer, 8 = float clock, 9 = show main
private:
    bool m_on = false;
};
