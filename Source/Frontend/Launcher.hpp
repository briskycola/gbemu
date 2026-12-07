#pragma once

#include <QProcess>

// Starting bitrex starts a copy of itself that runs on its own, and the first
// process exits at once, so the shell that started it gets its prompt back.
// The copy never depends on the terminal: it doesn't read from or write to
// it, it runs in its own session on Unix, and on Windows outside the
// terminal's job, so closing the terminal doesn't end it.
//
// On macOS, bitrex started from Finder, the Dock or open doesn't start a copy:
// it already runs on its own, and macOS keeps track of the app by the process
// it started, so that process has to stay.
class Launcher
{
    public:
        // Whether this process is that copy
        static bool isDetachedCopy();

        // Whether to start the copy: not in the copy itself, and on macOS
        // only when started from a terminal
        static bool shouldStartDetachedCopy();

        // Starts the copy with the same arguments. Returns whether it started.
        // Needs a QCoreApplication.
        static bool startDetachedCopy();

    private:
#ifdef Q_OS_WIN
        // Starts the copy outside the terminal's job
        static void breakAwayFromJob(QProcess::CreateProcessArguments *arguments);
#endif
};
