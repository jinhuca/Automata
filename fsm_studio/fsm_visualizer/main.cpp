#include <QApplication>
#include <QFont>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScreen>
#include <QSettings>
#include <QSplashScreen>
#include <QTimer>

#ifndef APP_VERSION
#define APP_VERSION "0.0.0" // normally injected from the CMake project version
#endif

// Build the splash image: a rounded brand-navy panel with the app logo, name,
// version and a "Starting…" line. Painted at the screen's device-pixel ratio so
// it stays crisp on HiDPI displays. Mirrors the sibling Graph Algorithm Studio.
static QPixmap makeSplashPixmap(qreal dpr)
{
    const int W = 460, H = 260;
    QPixmap pm(int(W * dpr), int(H * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(QColor("#132541")); // brand navy (dark theme surface)

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setPen(QPen(QColor("#264066"), 1));
    p.drawRect(QRectF(0.5, 0.5, W - 1.0, H - 1.0)); // thin border

    QPixmap logo(QStringLiteral(":/qt/qml/FsmStudio/appicon.png"));
    if (!logo.isNull()) {
        const int L = 84;
        QPixmap s = logo.scaled(int(L * dpr),
                                int(L * dpr),
                                Qt::KeepAspectRatio,
                                Qt::SmoothTransformation);
        s.setDevicePixelRatio(dpr);
        p.drawPixmap((W - L) / 2, 34, s);
    }

    p.setPen(QColor("#f8fafc"));
    QFont f = p.font();
    f.setPointSizeF(15);
    f.setBold(true);
    p.setFont(f);
    p.drawText(QRectF(0, 136, W, 28), Qt::AlignHCenter, QStringLiteral("FSM Studio"));

    p.setPen(QColor("#94a3b8"));
    QFont fv = p.font();
    fv.setPointSizeF(10);
    fv.setBold(false);
    p.setFont(fv);
    p.drawText(QRectF(0, 168, W, 20),
               Qt::AlignHCenter,
               QStringLiteral("v") + QStringLiteral(APP_VERSION));

    p.setPen(QColor("#64748b"));
    p.drawText(QRectF(0, H - 40, W, 20), Qt::AlignHCenter, QStringLiteral("Starting…"));

    p.end();
    return pm;
}

int main(int argc, char *argv[])
{
    // QApplication (not QGuiApplication) so we can use QSplashScreen from QtWidgets.
    QApplication app(argc, argv);
    // Identify the app so QSettings persists the last definition between runs.
    QCoreApplication::setOrganizationName(QStringLiteral("fsm_studio"));
    QCoreApplication::setApplicationName(QStringLiteral("fsm_visualizer"));
    QCoreApplication::setApplicationVersion(
        QStringLiteral(APP_VERSION)); // -> Qt.application.version
    // Window / taskbar icon (the frameless window has no native title bar, so this
    // drives the taskbar and Alt-Tab entry at runtime).
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/FsmStudio/appicon.png")));
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    // Splash — shown BEFORE the engine load + session restore, which run on and
    // block the GUI thread (a large last-session machine can take a moment). The OS
    // keeps the splash on screen through that work; we dismiss it when the main
    // window presents its first frame, so there's no blank gap. Place it on the
    // monitor where the window will restore, using the saved geometry's CENTRE to
    // pick the screen (robust across multi-monitor setups). Defaults match Main.qml's
    // window defaults so first run agrees too.
    QSettings settings;
    const QRect savedRect(settings.value(QStringLiteral("winX"), 120).toInt(),
                          settings.value(QStringLiteral("winY"), 80).toInt(),
                          settings.value(QStringLiteral("winWidth"), 1200).toInt(),
                          settings.value(QStringLiteral("winHeight"), 820).toInt());
    QScreen *scr = QGuiApplication::screenAt(savedRect.center());
    if (!scr) {
        const QList<QScreen *> screens = app.screens();
        scr = screens.isEmpty() ? app.primaryScreen() : screens.constFirst();
    }
    const qreal dpr = scr ? scr->devicePixelRatio() : 1.0;

    QSplashScreen splash(makeSplashPixmap(dpr));
    if (scr)
        splash.move(scr->geometry().center().x() - splash.width() / 2,
                    scr->geometry().center().y() - splash.height() / 2);
    splash.show();
    splash.repaint(); // force the splash to paint before the (blocking) engine load
    app.processEvents();

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        [] { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);
    engine.loadFromModule("FsmStudio", "Main");
    if (engine.rootObjects().isEmpty())
        return -1;

    // Dismiss the splash on the first document window's first rendered frame (no
    // blank gap), with a safety timeout in case that signal never arrives. The QML
    // root is now a non-visual controller (FSM Studio is multi-document) that
    // creates the document window(s) during load, so find the first visible
    // top-level QQuickWindow rather than casting the root object.
    QQuickWindow *firstWin = nullptr;
    const QList<QWindow *> topWins = app.topLevelWindows();
    for (QWindow *w : topWins) {
        if (auto *qw = qobject_cast<QQuickWindow *>(w)) {
            if (!firstWin)
                firstWin = qw; // fall back to any window if none report visible yet
            if (qw->isVisible()) {
                firstWin = qw;
                break;
            }
        }
    }
    if (firstWin) {
        QObject::connect(
            firstWin,
            &QQuickWindow::frameSwapped,
            &splash,
            [&splash] { splash.close(); },
            Qt::SingleShotConnection);
    } else {
        splash.close();
    }
    QTimer::singleShot(8000, &splash, [&splash] { splash.close(); });

    return app.exec();
}
