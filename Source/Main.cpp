#include "Frontend/Launcher.hpp"
#include "Frontend/MainWindow.hpp"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QString>
#include <exception>

// bitrex is used only through its windows: games are opened with File > Open
// ROM, and boot ROMs are chosen in the Settings window. It takes no command
// line arguments. Started from a terminal, it runs as a copy of itself,
// detached from the terminal, and returns at once (see Launcher).
int main(int argc, char **argv)
{
    // Start the detached copy, with only Qt's core so this exits quickly. If
    // it can't be started, bitrex runs here instead.
    if (Launcher::shouldStartDetachedCopy())
    {
        QCoreApplication launcher(argc, argv);
        if (Launcher::startDetachedCopy()) return 0;
    }

    QApplication application(argc, argv);
    application.setApplicationName("bitrex");
    application.setApplicationDisplayName("bitrex");
    // The version in CMakeLists.txt, which Help > About bitrex shows
    application.setApplicationVersion(QStringLiteral(BITREX_VERSION));
    // On Linux, the .desktop file that cmake --install puts in the
    // applications menu. Wayland shows its icon for bitrex's windows.
    QGuiApplication::setDesktopFileName(QStringLiteral(BITREX_APP_ID));
#ifndef Q_OS_MACOS
    // Every window's icon, from the PNGs of each size built into bitrex (see
    // CMakeLists.txt). On macOS the Dock shows bitrex.app's own icon instead.
    QIcon icon;
    const QDir icons(QStringLiteral(":/icons"));
    for (const QString &file : icons.entryList(QDir::Files)) icon.addFile(icons.filePath(file));
    QApplication::setWindowIcon(icon);
#endif
    // Errors the window doesn't catch still get a message before bitrex ends
    std::set_terminate(MainWindow::reportUncaughtException);

    MainWindow window;
    window.show();
    return application.exec();
}
