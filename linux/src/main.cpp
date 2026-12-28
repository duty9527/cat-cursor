#include "Lang.hpp"
#include "Model.hpp"
#include "Overlay.hpp"
#include "Renderer.hpp"
#include "SelfTest.hpp"
#include "Still.hpp"
#include "Studio.hpp"
#include "System.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QSocketNotifier>
#include <QSystemTrayIcon>
#include <QTimer>

#include <csignal>
#include <cstdio>
#include <sys/socket.h>
#include <unistd.h>

using namespace cat;

static int g_sigFd[2] = {-1, -1};

static void unixSignalHandler(int) {
    char b = 1;
    if (g_sigFd[0] >= 0) {
        auto _ = ::write(g_sigFd[0], &b, 1);
        (void)_;
    }
}

static QString ipcSocketName() {
    QByteArray xdg = qgetenv("XDG_RUNTIME_DIR");
    QString dir = xdg.isEmpty() ? QString("/tmp") : QString::fromLocal8Bit(xdg);
    return dir + "/cat-cursor-ipc.sock";
}

static bool sendRemoteCommand(const QByteArray& cmd) {
    QLocalSocket sock;
    sock.connectToServer(ipcSocketName());
    if (!sock.waitForConnected(250)) return false;
    sock.write(cmd + "\n");
    sock.flush();
    sock.waitForBytesWritten(250);
    sock.disconnectFromServer();
    return true;
}

int main(int argc, char** argv) {
    QStringList args;
    for (int i = 1; i < argc; ++i) args << QString::fromLocal8Bit(argv[i]);

    // Quick restore-cursor helper (no GUI needed)
    if (args.contains("--restore-cursor")) {
        SystemPointer::restoreFromSavedState();
        std::printf("Restored cursor theme: %s (%d)\n",
                    SystemPointer::instance().originalTheme().toUtf8().constData(),
                    SystemPointer::instance().originalSize());
        return 0;
    }
    if (args.contains("--test-cursor")) {
        QApplication a(argc, argv);
        auto& sp = SystemPointer::instance();
        std::printf("Original cursor: %s (%d)\n", sp.originalTheme().toUtf8().constData(), sp.originalSize());
        sp.apply(true, true);
        bool dotOk = QFile::exists(QDir::homePath() + "/.local/share/icons/cat-cursor-dot/cursors/default");
        sp.apply(true, false);
        bool noneOk = QFile::exists(QDir::homePath() + "/.local/share/icons/cat-cursor-none/cursors/default");
        sp.restore(true);
        std::printf("dotOk=%d noneOk=%d restored=%s\n", dotOk, noneOk, sp.originalTheme().toUtf8().constData());
        return (dotOk && noneOk) ? 0 : 1;
    }

    // Remote control commands for an already-running instance
    for (const char* cmd : {"--toggle", "--yarn", "--studio", "--quit"}) {
        if (args.contains(cmd)) {
            if (sendRemoteCommand(QByteArray(cmd))) return 0;
            if (QString(cmd) == "--quit") return 0;
            // If not running yet and user ran --toggle or --studio, fall through to start the app
            break;
        }
    }

    QApplication app(argc, argv);
    app.setApplicationName("Cat Cursor");
    app.setOrganizationName("CatCursor");
    app.setQuitOnLastWindowClosed(false);

    // Offline CLI commands (--logictest, --sheet, --heroes, --toys)
    if (args.contains("--logictest")) {
        bool ok = SelfTest::runLogic();
        OffscreenRenderer::instance().shutdown();
        return ok ? 0 : 1;
    }
    if (int idx = args.indexOf("--sheet"); idx >= 0 && idx + 1 < args.size()) {
        bool ok = Still::renderSheet(args[idx + 1]);
        OffscreenRenderer::instance().shutdown();
        return ok ? 0 : 1;
    }
    if (int idx = args.indexOf("--heroes"); idx >= 0 && idx + 1 < args.size()) {
        bool ok = Still::renderHeroes(args[idx + 1]);
        OffscreenRenderer::instance().shutdown();
        return ok ? 0 : 1;
    }
    if (int idx = args.indexOf("--toys"); idx >= 0 && idx + 1 < args.size()) {
        bool ok = Still::renderToys(args[idx + 1]);
        OffscreenRenderer::instance().shutdown();
        return ok ? 0 : 1;
    }
    if (int idx = args.indexOf("--sproutsheet"); idx >= 0 && idx + 1 < args.size()) {
        bool ok = Still::renderSproutSheet(args[idx + 1]);
        OffscreenRenderer::instance().shutdown();
        return ok ? 0 : 1;
    }
    if (int idx = args.indexOf("--icon"); idx >= 0 && idx + 2 < args.size()) {
        int px = args[idx + 1].toInt();
        bool ok = px > 0 && Still::appIcon(Style::builtins()[0], px).save(args[idx + 2], "PNG");
        OffscreenRenderer::instance().shutdown();
        return ok ? 0 : 1;
    }
    if (int idx = args.indexOf("--snapstudio"); idx >= 0 && idx + 1 < args.size()) {
        QString outPath = args[idx + 1];
        Model m;
        if (args.contains("--parts")) m.setLook(Look::Parts);
        Overlay ov(&m);
        StudioWindow w(&m, &ov);
        w.show();
        QTimer::singleShot(600, &app, [&]() {
            w.grab().save(outPath, "PNG");
            w.close();
            OffscreenRenderer::instance().shutdown();
            app.quit();
        });
        return app.exec();
    }

    // Single-instance check: if another instance is alive, ask it to open Studio and exit
    if (!args.contains("--selftest") && sendRemoteCommand("--studio")) {
        return 0;
    }

    // Install POSIX signal handlers so SIGINT/SIGTERM cleanly restores the user's cursor!
    if (::socketpair(AF_UNIX, SOCK_STREAM, 0, g_sigFd) == 0) {
        auto* sn = new QSocketNotifier(g_sigFd[1], QSocketNotifier::Read, &app);
        QObject::connect(sn, &QSocketNotifier::activated, &app, [&]() {
            char tmp[16];
            auto _ = ::read(g_sigFd[1], tmp, sizeof(tmp));
            (void)_;
            app.quit();
        });
        std::signal(SIGINT, unixSignalHandler);
        std::signal(SIGTERM, unixSignalHandler);
        std::signal(SIGHUP, unixSignalHandler);
    }

    Model model;
    Overlay overlay(&model);
    std::unique_ptr<StudioWindow> studio;

    auto openStudio = [&]() {
        if (!studio) studio = std::make_unique<StudioWindow>(&model, &overlay);
        studio->refreshAll();
        studio->show();
        studio->raise();
        studio->activateWindow();
    };

    // Local control socket server (--toggle, --yarn, --studio, --quit)
    QLocalServer::removeServer(ipcSocketName());
    QLocalServer ipcServer;
    ipcServer.listen(ipcSocketName());
    QObject::connect(&ipcServer, &QLocalServer::newConnection, &app, [&]() {
        while (auto* client = ipcServer.nextPendingConnection()) {
            QObject::connect(client, &QLocalSocket::readyRead, &app, [&, client]() {
                QByteArray cmd = client->readAll().trimmed();
                if (cmd == "--toggle") model.setEnabled(!model.enabled);
                else if (cmd == "--yarn") overlay.toggleYarn();
                else if (cmd == "--studio") openStudio();
                else if (cmd == "--quit") app.quit();
            });
            QObject::connect(client, &QLocalSocket::disconnected, client, &QLocalSocket::deleteLater);
        }
    });

    // System tray icon + context menu
    QSystemTrayIcon tray;
    QMenu trayMenu;
    bool lastTraySounds = model.sounds;
    auto rebuildTrayIcons = [&]() {
        Style s = model.current();
        QImage hd = Still::head(s, 64);
        if (!hd.isNull()) tray.setIcon(QIcon(QPixmap::fromImage(hd)));
        QImage ai = Still::appIcon(s, 256, model.look);
        if (!ai.isNull()) app.setWindowIcon(QIcon(QPixmap::fromImage(ai)));
        tray.setToolTip("Cat Cursor — " + s.title());
    };
    auto rebuildTrayMenu = [&]() {
        lastTraySounds = model.sounds;
        trayMenu.clear();
        QAction* toggleAct = trayMenu.addAction(L(model.enabled ? "menu.off" : "menu.on") + "  (Ctrl+Alt+Shift+C)");
        QObject::connect(toggleAct, &QAction::triggered, &app, [&]() { model.setEnabled(!model.enabled); });

        QAction* yarnAct = trayMenu.addAction(L(overlay.hasYarn() ? "menu.yarnAway" : "menu.yarnThrow"));
        yarnAct->setEnabled(model.enabled);
        QObject::connect(yarnAct, &QAction::triggered, &app, [&]() { overlay.toggleYarn(); });

        QMenu* styleSub = trayMenu.addMenu(L("gallery.title"));
        for (const auto& st : model.all()) {
            QAction* a = styleSub->addAction(st.title());
            a->setCheckable(true);
            a->setChecked(st.id == model.selected);
            QString id = st.id;
            QObject::connect(a, &QAction::triggered, &app, [&model, id]() { model.setSelected(id); });
        }

        QAction* soundAct = trayMenu.addAction(L("menu.sounds"));
        soundAct->setCheckable(true);
        soundAct->setChecked(model.sounds);
        QObject::connect(soundAct, &QAction::triggered, &app, [&](bool) {
            bool next = !model.sounds;
            model.setSounds(next);
            if (next) model.playSound(Act::Meow);
        });

        trayMenu.addSeparator();
        QAction* studioAct = trayMenu.addAction(L("menu.customize"));
        QObject::connect(studioAct, &QAction::triggered, &app, openStudio);

        QAction* quitAct = trayMenu.addAction(L("menu.quit"));
        QObject::connect(quitAct, &QAction::triggered, &app, &QCoreApplication::quit);
    };
    auto rebuildTray = [&]() {
        rebuildTrayIcons();
        rebuildTrayMenu();
    };

    tray.setContextMenu(&trayMenu);
    QObject::connect(&tray, &QSystemTrayIcon::activated, &app, [&](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) openStudio();
    });

    QObject::connect(&model, &Model::toggled, &app, [&](bool on) {
        if (on) overlay.start(); else overlay.stop();
        rebuildTrayMenu();
    });
    QObject::connect(&model, &Model::styleChanged, &app, rebuildTray);
    QObject::connect(&model, &Model::lookChanged, &app, rebuildTrayIcons);
    QObject::connect(&model, &Model::languageChanged, &app, rebuildTrayMenu);
    QObject::connect(&model, &Model::settingsChanged, &app, [&]() {
        if (lastTraySounds != model.sounds) rebuildTrayMenu();
    });
    QObject::connect(&overlay, &Overlay::yarnChanged, &app, [&](bool) { rebuildTrayMenu(); });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, [&]() {
        model.save();
        overlay.stop();
        studio.reset();
        OffscreenRenderer::instance().shutdown();
        SystemPointer::instance().restore(true);
        QLocalServer::removeServer(ipcSocketName());
    });

    rebuildTray();
    tray.show();

    // Scripted overlay self-test mode (doesn't touch real cursor!)
    if (args.contains("--selftest")) {
        double duration = args.contains("--long") ? 22.0 : 8.0;
        QVector<MonitorInfo> mons = HyprlandIPC::instance().monitors();
        QPointF center(600, -450);
        if (!mons.isEmpty()) {
            center = QPointF(mons[0].x + mons[0].width * 0.5, -(mons[0].y + mons[0].height * 0.5));
        }
        overlay.script = [center, duration](double t) -> std::optional<MouseSample> {
            if (t > duration) return std::nullopt;
            MouseSample x;
            x.p = center;
            if (t < 1.5) x.p = QPointF(center.x() + 260 * std::cos(t * 3), center.y() + 140 * std::sin(t * 3));
            else if (t < 2.8) { if (std::abs(t - 2.1) < 0.012) x.leftClicks = 1; }
            else if (t < 3.8) x.scroll = 5.0;
            else if (t < 5.0) { if (std::abs(t - 4.2) < 0.012) x.volume = 0.8f; }
            else if (t < 6.4) x.p = QPointF(center.x() + 150 * std::sin(t * 25), center.y());
            return x;
        };
        QObject::connect(&overlay, &Overlay::scriptFinished, &app, &QCoreApplication::quit);
        overlay.start();
        return app.exec();
    }

    if (model.enabled) overlay.start();
    if (!args.contains("--background") && !args.contains("--toggle")) {
        openStudio();
    }

    return app.exec();
}
