#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QPainter>
#include <QLockFile>
#include <QStandardPaths>
#include <QDir>
#include <QTimer>
#include <QCommandLineParser>
#include <QtMath>
#include <QWindow>
#include <functional>

#include "settingsmap.h"
#include "timesource.h"
#include "soundengine.h"
#include "inputlocker.h"
#include "sysutil.h"
#include "fun.h"
#include "stats.h"
#include "tasks.h"
#include "timetable.h"
#include "pomodoro.h"

static QIcon makeIcon(const QColor &accent) {
    QPixmap pm(256, 256);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(18, 18, 18));
    p.setPen(QPen(accent, 14));
    p.drawEllipse(QRectF(14, 14, 228, 228));
    p.setPen(QPen(Qt::white, 16, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(128, 128), QPointF(128, 58));
    p.setPen(QPen(accent, 12, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(128, 128), QPointF(178, 158));
    return QIcon(pm);
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("FocusX");
    app.setOrganizationName("FocusX");
    app.setApplicationVersion("23.0");
    app.setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle("Basic");
    const QIcon icon = makeIcon(QColor("#00E5FF"));
    app.setWindowIcon(icon);

    QCommandLineParser cli;
    cli.addOption({"autostart", "Launched by login autostart"});
    cli.addOption({"selftest", "Scripted fast-forward scenario with screenshots (dev)", "dir"});
    cli.addOption({"shots", "Save screenshots of every page and quit (testing)", "dir"});
    cli.process(app);

    const QString shotsDir = cli.value("shots");
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/focusx-single.lock");
    lock.setStaleLockTime(0);
    if (shotsDir.isEmpty() && !lock.tryLock(50)) return 0;   // one instance only

    SettingsMap settings;
    SysUtil sys;
    sys.setConfigPath(settings.configPath());
    TimeSource timeSrc(&settings);
    SoundEngine sounds(&settings);
    InputLocker locker;
    Fun fun;
    Stats stats(sys.dataDir());
    Tasks tasks(sys.dataDir());
    Timetable timetable(&settings, &timeSrc, sys.dataDir());
    Pomodoro pomo(&settings, &timeSrc, &sounds, &locker, &sys, &fun, &stats, &tasks);
    pomo.setSlotRemaining([&timetable] { return timetable.remainingSec(); });
    QObject::connect(&timetable, &Timetable::slotStarted, &pomo, &Pomodoro::beginSlot);
    QObject::connect(&timetable, &Timetable::slotEnded, &pomo, &Pomodoro::endSlot);
    sounds.refreshAmbient();

    HotkeyFilter hotkeys;
    app.installNativeEventFilter(&hotkeys);
    hotkeys.setEnabled(settings.b("hotkeys"));

    QQmlApplicationEngine engine;
    QQmlContext *ctx = engine.rootContext();
    ctx->setContextProperty("settings", &settings);
    ctx->setContextProperty("timeSrc", &timeSrc);
    ctx->setContextProperty("sounds", &sounds);
    ctx->setContextProperty("locker", &locker);
    ctx->setContextProperty("sys", &sys);
    ctx->setContextProperty("fun", &fun);
    ctx->setContextProperty("stats", &stats);
    ctx->setContextProperty("tasks", &tasks);
    ctx->setContextProperty("timetable", &timetable);
    ctx->setContextProperty("pomo", &pomo);
    ctx->setContextProperty("startHidden", cli.isSet("autostart") && settings.b("startMinimized"));
    ctx->setContextProperty("screenshotMode", !shotsDir.isEmpty());

    const char *files[] = {"Main", "Overlay", "GraceBanner", "FloatTimer", "FloatClock"};
    for (const char *f : files) engine.load(QUrl(QStringLiteral("qrc:/FocusX/%1.qml").arg(f)));
    if (engine.rootObjects().size() < 5) { qCritical("QML failed to load"); return 1; }
    QObject *mainWin = engine.rootObjects().first();

    // tray
    QSystemTrayIcon tray(icon);
    QMenu menu;
    auto showMain = [mainWin] { QMetaObject::invokeMethod(mainWin, "showMain"); };
    menu.addAction("Show FocusX", showMain);
    menu.addAction("Start / pause focus", &pomo, &Pomodoro::startPause);
    menu.addAction("Toggle floating timer", [&settings] { settings.put("ftOn", !settings.b("ftOn")); });
    menu.addAction("Toggle floating clock", [&settings] { settings.put("fcOn", !settings.b("fcOn")); });
    menu.addSeparator();
    menu.addAction("Quit", [&pomo, mainWin] { if (pomo.canQuit()) QMetaObject::invokeMethod(mainWin, "quitApp"); });
    tray.setContextMenu(&menu);
    tray.setToolTip("FocusX");
    if (QSystemTrayIcon::isSystemTrayAvailable() && shotsDir.isEmpty()) tray.show();
    QObject::connect(&tray, &QSystemTrayIcon::activated, [showMain](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) showMain();
    });
    QObject::connect(&pomo, &Pomodoro::toast, [&](const QString &t, const QString &m) {
        if (settings.b("notify") && tray.isVisible()) tray.showMessage(t, m, QSystemTrayIcon::NoIcon, 4000);
    });
    QObject::connect(&stats, &Stats::achievementUnlocked, [&](const QString &n) {
        if (tray.isVisible()) tray.showMessage("Achievement unlocked", n, QSystemTrayIcon::NoIcon, 5000);
    });

    // settings side effects
    QObject::connect(&settings, &SettingsMap::keyChanged, [&](const QString &k) {
        if (k == "autostart") sys.setAutostart(settings.b("autostart"));
        else if (k == "hotkeys") hotkeys.setEnabled(settings.b("hotkeys"));
    });
    QObject::connect(&hotkeys, &HotkeyFilter::hotkey, [&](int id) {
        if (id == 6) pomo.startPause();
        else if (id == 7) settings.put("ftOn", !settings.b("ftOn"));
        else if (id == 8) settings.put("fcOn", !settings.b("fcOn"));
        else if (id == 9) QMetaObject::invokeMethod(mainWin, "showMain");
    });
    QObject::connect(&app, &QApplication::aboutToQuit, [&] { pomo.shutdown(); locker.unlock(); });

    if (!shotsDir.isEmpty()) {
        QDir().mkpath(shotsDir);
        auto *win = qobject_cast<QQuickWindow *>(mainWin);
        auto *step = new int(0);
        auto *t = new QTimer(&app);
        t->setInterval(900);
        QObject::connect(t, &QTimer::timeout, [=, &app] {
            if (*step > 0) win->grabWindow().save(QStringLiteral("%1/page%2.png").arg(shotsDir).arg(*step - 1));
            if (*step >= 7) { app.quit(); return; }
            QMetaObject::invokeMethod(mainWin, "goPage", Q_ARG(QVariant, *step));
            ++*step;
        });
        t->start();
    }
    if (cli.isSet("selftest")) {
        const QString dir = cli.value("selftest");
        QDir().mkpath(dir);
        auto shot = [dir](const QString &name) {
            int n = 0;
            for (QWindow *w : QGuiApplication::allWindows())
                if (auto *q = qobject_cast<QQuickWindow *>(w); q && q->isVisible())
                    q->grabWindow().save(QStringLiteral("%1/%2_%3.png").arg(dir, name).arg(n++));
        };
        QObject::connect(&pomo, &Pomodoro::stateChanged, [&pomo] { qInfo() << "STATE" << pomo.label() << pomo.timeText() << "task:" << pomo.task(); });
        QObject::connect(&timetable, &Timetable::slotStarted, [](const QString &t) { qInfo() << "SLOT START" << t; });
        QObject::connect(&timetable, &Timetable::slotEnded, [] { qInfo() << "SLOT END"; });
        auto at = [&app](int ms, std::function<void()> f) { QTimer::singleShot(ms, &app, f); };
        if (qEnvironmentVariableIsSet("FOCUSX_TEST_SLEEP")) {
            at(200, [&] { const QTime n = QTime::currentTime(); settings.put("graceSec", 10); settings.put("sleepOn", true);
                          settings.put("sleepTime", n.addSecs(-120).toString("HH:mm")); settings.put("wakeTime", n.addSecs(3600).toString("HH:mm")); });
            at(1200, [&] { qInfo() << "SLEEP state" << pomo.state() << "overlay" << pomo.overlayVisible(); pomo.typedText("letmein"); });
            at(1800, [&] { qInfo() << "GRACE" << pomo.graceActive() << pomo.graceLeft() << "overlay" << pomo.overlayVisible(); shot("sleep_grace"); });
            at(6500, [&] { qInfo() << "AFTER GRACE (dry-run shutdown expected above) grace" << pomo.graceActive(); app.quit(); });
            return app.exec();
        }
        at(200, [&] { settings.put("workMin", 1); settings.put("breakSec", 60); settings.put("autoRun", false); settings.put("fcOn", true);
                      settings.put("ambient", "rain"); pomo.startPause(); });
        at(1500, [&] { shot("1focus"); });
        at(4200, [&] { shot("2break"); qInfo() << "locked?" << locker.locked() << "overlay" << pomo.overlayVisible(); });
        at(7000, [&] { qInfo() << "TODAY" << stats.today(); qInfo() << "LEVEL" << stats.level(); pomo.reset();
                       settings.put("ttMode", "sequence"); timetable.loadPreset("Blank");
                       const QTime n = QTime::currentTime();
                       timetable.addSlot(n.addSecs(-60).toString("HH:mm"), n.addSecs(120).toString("HH:mm"));
                       timetable.addSlot(n.addSecs(120).toString("HH:mm"), n.addSecs(300).toString("HH:mm"));
                       const int d = timeSrc.weekday();
                       timetable.setCell(d, 0, {{"title", "Django ORM"}, {"color", "#2979FF"}});
                       timetable.setCell(d, 1, {{"title", "Assembly language"}, {"color", "#D81B60"}});
                       QMetaObject::invokeMethod(mainWin, "goPage", Q_ARG(QVariant, 1));
                       timetable.start(); });
        at(8800, [&] { shot("3timetable_half"); });
        at(12500, [&] { shot("4timetable_second"); });
        at(16500, [&] { qInfo() << "RUNNING" << timetable.running() << timetable.message(); qInfo() << "TODAY" << stats.today(); shot("5done"); app.quit(); });
    }
    return app.exec();
}
