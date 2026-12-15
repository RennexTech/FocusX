#pragma once
#include <QObject>
#include <QHash>
#include <QSoundEffect>
#include "settingsmap.h"

// Chimes + ambient noise are generated as WAV files at first run, so no audio assets are needed.
class SoundEngine : public QObject {
    Q_OBJECT
public:
    SoundEngine(SettingsMap *s, QObject *parent = nullptr);
    Q_INVOKABLE void play(const QString &name, bool force = false);
    Q_INVOKABLE void refreshAmbient();   // call when ambient / volume settings change
    void setAmbientPaused(bool paused);
private:
    QString ensureFile(const QString &name);
    QSoundEffect *effect(const QString &name);
    SettingsMap *m_s;
    QString m_dir;
    QHash<QString, QSoundEffect *> m_fx;
    QSoundEffect *m_amb = nullptr;
    QString m_ambKind;
    bool m_ambPaused = false;
};
