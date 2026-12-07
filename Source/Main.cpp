#include "Frontend/Launcher.hpp"
#include "Frontend/MainWindow.hpp"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QString>
#include <QStringList>
#include <exception>

// Usage: gbemu [rom]
//
// Started from a terminal, gbemu runs as a copy of itself, detached from the
// terminal, and returns at once (see Launcher). Boot ROMs are chosen in the
// Settings window.
int main(int argc, char **argv)
{
    // Start the detached copy, with only Qt's core so this exits quickly. If
    // it can't be started, gbemu runs here instead.
    if (Launcher::shouldStartDetachedCopy())
    {
        QCoreApplication launcher(argc, argv);
        if (Launcher::startDetachedCopy()) return 0;
    }

    QApplication application(argc, argv);
    application.setApplicationName("gbemu");
    application.setApplicationDisplayName("gbemu");
    // On Linux, the .desktop file that cmake --install puts in the
    // applications menu. Wayland shows its icon for gbemu's windows.
    QGuiApplication::setDesktopFileName(QStringLiteral(GBEMU_APP_ID));
#ifndef Q_OS_MACOS
    // Every window's icon, from the PNGs of each size built into gbemu (see
    // CMakeLists.txt). On macOS the Dock shows gbemu.app's own icon instead.
    QIcon icon;
    const QDir icons(QStringLiteral(":/icons"));
    for (const QString &file : icons.entryList(QDir::Files)) icon.addFile(icons.filePath(file));
    QApplication::setWindowIcon(icon);
#endif
    // Errors the window doesn't catch still get a message before gbemu ends
    std::set_terminate(MainWindow::reportUncaughtException);

    // The first argument is the ROM
    const QStringList romArguments = QCoreApplication::arguments().mid(1);

    MainWindow window;
    window.show();
    if (!romArguments.isEmpty()) window.loadInitialROM(romArguments.first());
    return application.exec();
}
