#pragma once
#include <QObject>

// Real keyboard/mouse blocking: Windows low-level hooks, macOS event tap (needs Accessibility permission).
// Linux/Wayland has no global-block API, so there the fullscreen overlay does a Qt grab (soft lock).
class InputLocker : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool locked READ locked NOTIFY lockedChanged)
    Q_PROPERTY(bool hardLockSupported READ hardLockSupported CONSTANT)
public:
    explicit InputLocker(QObject *parent = nullptr);
    ~InputLocker() override;
    bool locked() const { return m_locked; }
    bool hardLockSupported() const;
    Q_INVOKABLE bool lock(bool keyboard, bool mouse);
    Q_INVOKABLE void unlock();
    Q_INVOKABLE void grabWindow(QObject *window, bool on);   // soft lock for Linux / fallback
    void emitKey(int vk) { emit charTyped(vk); }
signals:
    void lockedChanged();
    void charTyped(int vk);   // A-Z and Backspace seen while locked (Windows hook only)
private:
    bool m_locked = false;
    struct Impl;
    Impl *d = nullptr;
};
