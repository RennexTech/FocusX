#include "soundengine.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <QRandomGenerator>
#include <QtMath>
#include <QtEndian>
#include <vector>

namespace {
constexpr int kRate = 22050;
using Buf = std::vector<float>;

void tone(Buf &b, double f, int ms, double vol = 0.45) {
    const int n = kRate * ms / 1000;
    for (int i = 0; i < n; ++i) {
        const double t = double(i) / kRate;
        const double att = qMin(1.0, i / (kRate * 0.005));
        const double env = att * qExp(-3.2 * double(i) / n);
        b.push_back(float(vol * env * (qSin(2 * M_PI * f * t) + 0.25 * qSin(4 * M_PI * f * t))));
    }
}
void rest(Buf &b, int ms) { b.insert(b.end(), size_t(kRate) * ms / 1000, 0.f); }

QByteArray toWav(const Buf &b) {
    QByteArray pcm;
    pcm.resize(int(b.size() * 2));
    qint16 *p = reinterpret_cast<qint16 *>(pcm.data());
    for (size_t i = 0; i < b.size(); ++i) p[i] = qint16(qBound(-1.f, b[i], 1.f) * 32000.f);
    QByteArray h;
    auto w32 = [&](quint32 v) { char c[4]; qToLittleEndian(v, c); h.append(c, 4); };
    auto w16 = [&](quint16 v) { char c[2]; qToLittleEndian(v, c); h.append(c, 2); };
    h.append("RIFF"); w32(36 + pcm.size()); h.append("WAVEfmt "); w32(16); w16(1); w16(1);
    w32(kRate); w32(kRate * 2); w16(2); w16(16); h.append("data"); w32(pcm.size());
    return h + pcm;
}

// seamless loop: generate L+F samples, crossfade the tail into the head
Buf loopify(const Buf &raw, int fade) {
    const int L = int(raw.size()) - fade;
    Buf out(raw.begin(), raw.begin() + L);
    for (int i = 0; i < fade; ++i) {
        const float k = float(i) / fade;
        out[i] = raw[i] * k + raw[L + i] * (1.f - k);
    }
    return out;
}

Buf noise(const QString &kind) {
    const int secs = 8, fade = kRate / 2, n = kRate * secs + fade;
    Buf raw(n);
    auto *rng = QRandomGenerator::global();
    auto w = [&] { return float(rng->generateDouble() * 2.0 - 1.0); };
    if (kind == "white") {
        for (auto &v : raw) v = w() * 0.25f;
    } else if (kind == "brown") {
        float last = 0;
        for (auto &v : raw) { last = (last + 0.02f * w()) / 1.02f; v = last * 3.2f; }
    } else if (kind == "pink") {
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        for (auto &v : raw) {
            const float x = w();
            b0 = 0.99886f * b0 + x * 0.0555179f; b1 = 0.99332f * b1 + x * 0.0750759f;
            b2 = 0.96900f * b2 + x * 0.1538520f; b3 = 0.86650f * b3 + x * 0.3104856f;
            b4 = 0.55000f * b4 + x * 0.5329522f; b5 = -0.7616f * b5 - x * 0.0168980f;
            v = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + x * 0.5362f) * 0.07f; b6 = x * 0.115926f;
        }
    } else { // rain: hissy high-passed noise + random droplets
        float lp = 0;
        for (auto &v : raw) { const float x = w(); lp += 0.35f * (x - lp); v = (x - lp) * 0.16f; }
        for (int d = 0; d < secs * 60; ++d) {
            const int at = int(rng->bounded(n - 400));
            const float amp = 0.1f + 0.25f * float(rng->generateDouble());
            for (int i = 0; i < 300; ++i) raw[at + i] += amp * qExp(-i / 40.f) * w();
        }
    }
    return loopify(raw, fade);
}
}

SoundEngine::SoundEngine(SettingsMap *s, QObject *parent) : QObject(parent), m_s(s) {
    m_dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/sounds";
    QDir().mkpath(m_dir);
    connect(s, &SettingsMap::keyChanged, this, [this](const QString &k) {
        if (k == "ambient" || k == "ambientVol" || k == "volume" || k == "sound") refreshAmbient();
    });
}

QString SoundEngine::ensureFile(const QString &name) {
    const QString path = m_dir + "/" + name + ".wav";
    if (QFile::exists(path)) return path;
    Buf b;
    if (name == "start") { tone(b, 784, 110); tone(b, 1047, 240); }
    else if (name == "break") { tone(b, 659, 170); tone(b, 523, 170); tone(b, 392, 330); }
    else if (name == "warn") { for (int i = 0; i < 3; ++i) { tone(b, 1000, 110, 0.5); rest(b, 70); } }
    else if (name == "done") { tone(b, 523, 120); tone(b, 659, 120); tone(b, 784, 120); tone(b, 1047, 320); }
    else if (name == "tick") { tone(b, 1800, 25, 0.3); }
    else if (name == "alarm") { for (int i = 0; i < 4; ++i) { tone(b, 880, 160, 0.5); tone(b, 660, 160, 0.5); } }
    else if (name == "quack") { tone(b, 420, 70, 0.5); tone(b, 360, 120, 0.5); }
    else if (name == "white" || name == "pink" || name == "brown" || name == "rain") b = noise(name);
    else return QString();
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) { f.write(toWav(b)); f.close(); }
    return path;
}

QSoundEffect *SoundEngine::effect(const QString &name) {
    if (m_fx.contains(name)) return m_fx[name];
    const QString p = ensureFile(name);
    if (p.isEmpty()) return nullptr;
    auto *e = new QSoundEffect(this);
    e->setSource(QUrl::fromLocalFile(p));
    m_fx[name] = e;
    return e;
}

void SoundEngine::play(const QString &name, bool force) {
    if (!force && !m_s->b("sound")) return;
    if (QSoundEffect *e = effect(name)) {
        e->setVolume(m_s->i("volume") / 100.0);
        e->play();
    }
}

void SoundEngine::setAmbientPaused(bool p) { m_ambPaused = p; refreshAmbient(); }

void SoundEngine::refreshAmbient() {
    const QString kind = m_s->s("ambient");
    const bool want = m_s->b("sound") && kind != "off" && !m_ambPaused;
    if (!want) { if (m_amb) m_amb->stop(); return; }
    if (!m_amb || m_ambKind != kind) {
        if (m_amb) { m_amb->stop(); m_amb->deleteLater(); m_amb = nullptr; }
        const QString p = ensureFile(kind);
        if (p.isEmpty()) return;
        m_amb = new QSoundEffect(this);
        m_amb->setSource(QUrl::fromLocalFile(p));
        m_amb->setLoopCount(QSoundEffect::Infinite);
        m_ambKind = kind;
    }
    m_amb->setVolume(m_s->i("ambientVol") / 100.0 * m_s->i("volume") / 100.0);
    if (!m_amb->isPlaying()) m_amb->play();
}
