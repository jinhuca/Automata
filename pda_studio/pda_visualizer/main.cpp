#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#ifndef APP_VERSION
#  define APP_VERSION "0.0.0"  // normally injected from the CMake project version
#endif

// Make the bundled brand font (SST) the default UI font. The faces are embedded in
// the shared UiKit module's resources, so registering them here makes the app render
// identically on any machine regardless of installed fonts — the title bar and every
// otherwise-unstyled label inherits SST. Only the family changes; the platform's
// default size is kept. Faces referenced explicitly elsewhere (Consolas for code,
// OfficinaSerITCStd for the Knowledge body) are unaffected. Mirrors fsm_visualizer.
static void installBrandFont() {
  static const char* const kFaces[] = {
      "SST-Light", "SST-Roman",        "SST-Italic", "SST-Medium",
      "SST-Bold",  "SST-MediumItalic", "SST-Heavy",
  };
  bool loaded = false;
  for(const char* face : kFaces) {
    const QString path = QStringLiteral(":/qt/qml/UiKit/qml/fonts/%1.ttf").arg(face);
    if(QFontDatabase::addApplicationFont(path) != -1) loaded = true;
  }
  if(!loaded) {
    qWarning("installBrandFont: SST faces not found in resources; keeping the platform "
             "default UI font");
    return;
  }
  QFont appFont = QGuiApplication::font();
  appFont.setFamily(QStringLiteral("SST"));
  QGuiApplication::setFont(appFont);
}

int main(int argc, char* argv[]) {
  QGuiApplication app(argc, argv);
  // Identify the app so QSettings persists the last definition between runs.
  QCoreApplication::setOrganizationName(QStringLiteral("pda_studio"));
  QCoreApplication::setApplicationName(QStringLiteral("pda_visualizer"));
  QCoreApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
  // Window / taskbar icon (the frameless window drives the taskbar + Alt-Tab entry).
  app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/PdaStudio/appicon.png")));
  QQuickStyle::setStyle(QStringLiteral("Fusion"));
  installBrandFont();  // default UI font = embedded SST (before the engine loads)

  QQmlApplicationEngine engine;
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
  engine.loadFromModule("PdaStudio", "Main");
  if(engine.rootObjects().isEmpty()) return -1;
  return app.exec();
}
