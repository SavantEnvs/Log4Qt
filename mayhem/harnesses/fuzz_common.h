// Shared setup for the Log4Qt fuzz harnesses.
#pragma once
#include <QCoreApplication>
#include <QByteArray>
#include <QDir>
#include <QEvent>
#include <QString>
#include <cstdint>
#include <cstdlib>
#include <unistd.h>

#include "log4qt/logmanager.h"

namespace fuzz {

// Log4Qt uses QObject, static loggers and (for some appenders) threads: one
// QCoreApplication for the process, created before the first input.
inline void initApp()
{
    static int argc = 1;
    static char arg0[] = "log4qt_fuzz";
    static char *argv[] = {arg0, nullptr};
    static QCoreApplication *app = nullptr;
    if (!app)
    {
        // Keep Qt's own message handler out of the way; Log4Qt reports config
        // errors through its internal logLogger.
        qputenv("QT_LOGGING_RULES", "*.debug=false");
        app = new QCoreApplication(argc, argv);
    }
}

// There is no running event loop: deliver queued events and deleteLater()s
// after each input, or they pile up (and keep state) across iterations.
inline void drainEvents()
{
    QCoreApplication::sendPostedEvents(nullptr, 0);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

// Write the input to a fresh file under $TMPDIR with the given suffix; returns
// its path ('' on failure). The caller removes it.
inline QString writeTemp(const uint8_t *data, size_t size, const char *suffix)
{
    const char *tmp = getenv("TMPDIR");
    QByteArray path = QByteArray(tmp && *tmp ? tmp : "/tmp") + "/log4qt_fuzz_XXXXXX" + suffix;
    int fd = mkstemps(path.data(), static_cast<int>(strlen(suffix)));
    if (fd < 0)
        return {};
    size_t off = 0;
    while (off < size)
    {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0)
            break;
        off += static_cast<size_t>(w);
    }
    close(fd);
    return QString::fromLocal8Bit(path);
}

} // namespace fuzz
