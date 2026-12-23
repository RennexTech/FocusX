#include "fun.h"
#include "funlines.h"
#include <QRandomGenerator>
#include <QHash>
#include <QVector>
#include <algorithm>

// shuffled-deck draw: no repeats until the whole deck has been used
static int draw(const char *key, int count) {
    static QHash<QString, QVector<int>> decks;
    static QHash<QString, int> last;
    QVector<int> &d = decks[key];
    if (d.isEmpty()) {
        d.resize(count);
        for (int i = 0; i < count; ++i) d[i] = i;
        std::shuffle(d.begin(), d.end(), *QRandomGenerator::global());
        if (count > 1 && d.last() == last.value(key, -1)) std::swap(d[0], d[d.size() - 1]);
    }
    const int v = d.takeLast();
    last[key] = v;
    return v;
}

QString Fun::joke() const { return QString::fromUtf8(kJokes[draw("joke", kJokeCount)]); }
QString Fun::tip() const { return QString::fromUtf8(kTips[draw("tip", kTipCount)]); }
QString Fun::line() const { return QString::fromUtf8(kLines[draw("line", kLineCount)]); }
QString Fun::quote() const { return QString::fromUtf8(kQuotes[draw("quote", kQuoteCount)]); }
int Fun::jokeCount() const { return kJokeCount; }
int Fun::memeCount() const { return kMemeCount; }

QVariantMap Fun::meme() const {
    const MemeData &x = kMemes[draw("meme", kMemeCount)];
    return {{"kind", x.kind}, {"a", QString::fromUtf8(x.a)}, {"b", QString::fromUtf8(x.b)}, {"c", QString::fromUtf8(x.c)}, {"d", QString::fromUtf8(x.d)}};
}

QString Fun::duck(const QString &bug) const {
    if (bug.trimmed().isEmpty()) return "Quack? (Explain your bug to me.)";
    return QString::fromUtf8(kDuck[draw("duck", kDuckCount)]);
}
