#include "Frontend/Launcher.hpp"
#include <QCoreApplication>
#include <QProcess>
#include <QProcessEnvironment>
#include <QtGlobal>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
#ifdef Q_OS_MACOS
#include <unistd.h>
#endif

namespace launcher
{
    // Set in the copy's environment, so it knows not to start another
    static constexpr const char *DETACHED_COPY_VARIABLE = "BITREX_DETACHED_COPY";
}

bool Launcher::isDetachedCopy()
{
    return qEnvironmentVariableIsSet(launcher::DETACHED_COPY_VARIABLE);
}

bool Launcher::shouldStartDetachedCopy()
{
    if (isDetachedCopy()) return false;
#ifdef Q_OS_MACOS
    // Finder, the Dock and open start apps without a terminal
    return isatty(STDIN_FILENO) != 0;
#else
    return true;
#endif
}

#ifdef Q_OS_WIN
void Launcher::breakAwayFromJob(QProcess::CreateProcessArguments *arguments)
{
    arguments->flags |= CREATE_BREAKAWAY_FROM_JOB;
}
#endif

bool Launcher::startDetachedCopy()
{
    QProcess detachedCopy;
    detachedCopy.setProgram(QCoreApplication::applicationFilePath());
    detachedCopy.setArguments(QCoreApplication::arguments().mid(1));

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(launcher::DETACHED_COPY_VARIABLE, QStringLiteral("1"));
    detachedCopy.setProcessEnvironment(environment);

    // The copy doesn't read from or write to the terminal, which may close
    detachedCopy.setStandardInputFile(QProcess::nullDevice());
    detachedCopy.setStandardOutputFile(QProcess::nullDevice());
    detachedCopy.setStandardErrorFile(QProcess::nullDevice());

#ifdef Q_OS_WIN
    // Leave the terminal's job, as some terminals end every process in their
    // job when they close. A job that doesn't allow leaving it refuses to
    // start the copy, so then it is started inside the job instead.
    detachedCopy.setCreateProcessArgumentsModifier(&Launcher::breakAwayFromJob);
    if (detachedCopy.startDetached()) return true;
    detachedCopy.setCreateProcessArgumentsModifier(QProcess::CreateProcessArgumentModifier());
#endif
    // On Unix, Qt starts it in its own session, away from the terminal's
    return detachedCopy.startDetached();
}
