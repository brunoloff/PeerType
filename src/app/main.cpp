#include "session/identity.hpp"
#include "ui/page_images.hpp"
#include "ui/workspace.hpp"

#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QtQml/qqmlextensionplugin.h>

#include <exception>

Q_IMPORT_QML_PLUGIN(PeerTypePlugin)

namespace {

// The interface's fonts travel with the app (src/ui/fonts, OFL and MIT licensed).
void loadFonts() {
    for (const char *file : {":/qt/qml/PeerType/fonts/InterVariable.ttf",
                             ":/qt/qml/PeerType/fonts/JetBrainsMono-Variable.ttf",
                             ":/qt/qml/PeerType/fonts/tabler-icons-subset.ttf"})
        if (QFontDatabase::addApplicationFont(QString::fromLatin1(file)) < 0)
            qWarning("PeerType could not load the font %s", file);
    QFont font(QStringLiteral("Inter Variable"));
    font.setPixelSize(13);
    QGuiApplication::setFont(font);
}

// PEERTYPE_SCREENSHOT=file.png saves the window a few seconds after it opens, then quits:
// for checking the interface without a display (QT_QPA_PLATFORM=offscreen). PEERTYPE_SCREEN
// picks what is shown (see Main.qml).
void screenshotIfRequested(QQmlApplicationEngine &engine) {
    const QString path = qEnvironmentVariable("PEERTYPE_SCREENSHOT");
    if (path.isEmpty() || engine.rootObjects().isEmpty())
        return;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    const int delay = qEnvironmentVariableIsSet("PEERTYPE_SCREENSHOT_DELAY")
                          ? qEnvironmentVariableIntValue("PEERTYPE_SCREENSHOT_DELAY")
                          : 4000;
    QTimer::singleShot(delay, window, [window, path] {
        if (!window->grabWindow().save(path))
            qWarning("Could not save the screenshot to %s", qPrintable(path));
        QCoreApplication::exit(0);
    });
}

} // namespace

int main(int argc, char **argv) {
#if defined(Q_OS_LINUX)
    // File dialogs from the desktop (KDE's, GNOME's...) through its portal, unless chosen.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME"))
        qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
#endif
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("PeerType"));
    QGuiApplication::setApplicationVersion(QStringLiteral(PEERTYPE_VERSION));
    QGuiApplication::setOrganizationName(QStringLiteral("PeerType"));
    // The desktop file names the window's app to the desktop (Wayland's app id), which shows
    // its icon; a launcher of another name (the development one) says so.
    const QString desktopFile = qEnvironmentVariable("PEERTYPE_DESKTOP_FILE");
    QGuiApplication::setDesktopFileName(
        desktopFile.isEmpty() ? QStringLiteral("io.github.brunoloff.PeerType") : desktopFile);
    // The theme's icon under the app's id when installed (the desktop draws it at any size),
    // else the built-in one: the drawing, and pixel-fitted pictures for the small sizes.
    QIcon builtIn(QStringLiteral(":/icons/peertype.svg"));
    for (const int size : {16, 22, 24, 32, 48, 64, 128, 256, 512})
        builtIn.addFile(QStringLiteral(":/icons/peertype-%1.png").arg(size), QSize(size, size));
    const QIcon icon = QIcon::fromTheme(QStringLiteral("io.github.brunoloff.PeerType"), builtIn);
    QGuiApplication::setWindowIcon(icon);
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    loadFonts();

    peertype::session::DeviceKeys keys;
    try {
        keys = peertype::session::loadDeviceKeys(peertype::session::dataFolder());
    } catch (const std::exception &error) {
        qFatal("PeerType cannot use its data folder: %s", error.what());
    }
    peertype::ui::Workspace workspace(peertype::session::dataFolder(), keys);
    peertype::ui::Workspace::setInstance(&workspace);

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("pages"),
                            new peertype::ui::PageImages(workspace.pageSource()));
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("PeerType", "Main");
    if (argc > 1)
        workspace.openFolder(QString::fromLocal8Bit(argv[1]));
    // Push what this device answers for before going (docs/design.md, "Leaving"); not when
    // only taking a screenshot.
    if (qEnvironmentVariableIsEmpty("PEERTYPE_SCREENSHOT"))
        QObject::connect(&app, &QCoreApplication::aboutToQuit, &workspace,
                         [&workspace] { workspace.finish(std::chrono::seconds(15)); });
    screenshotIfRequested(engine);
    return QGuiApplication::exec();
}
