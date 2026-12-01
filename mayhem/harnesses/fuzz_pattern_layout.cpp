// Fuzzes PatternLayout(pattern).format(event): the conversion-pattern parser
// in helpers/patternformatter.cpp (widths, %d{...} date formats via DateTime,
// %X{} MDC lookups, %c{n} precision) and the formatter itself.
// Input: the first line is the conversion pattern, the rest is the message.
#include "fuzz_common.h"
#include "log4qt/patternlayout.h"
#include "log4qt/loggingevent.h"
#include "log4qt/logger.h"
#include <QHash>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz::initApp();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const QByteArray in(reinterpret_cast<const char *>(data), static_cast<qsizetype>(size));
    const qsizetype nl = in.indexOf('\n');
    const QString pattern = QString::fromUtf8(nl < 0 ? in : in.left(nl));
    const QString message = nl < 0 ? QString() : QString::fromUtf8(in.mid(nl + 1));

    QHash<QString, QString> props;
    props.insert(QStringLiteral("user"), QStringLiteral("alice"));
    props.insert(QStringLiteral("id"), QStringLiteral("42"));
    // Fixed timestamp so the output depends only on the input.
    const Log4Qt::LoggingEvent event(Log4Qt::Logger::logger(QStringLiteral("fuzz.pattern.layout")),
                                     Log4Qt::Level(Log4Qt::Level::WARN_INT), message,
                                     QStringLiteral("ndc.ctx"), props, QStringLiteral("worker"),
                                     qint64(1700000000123));
    Log4Qt::PatternLayout layout(pattern);
    (void)layout.format(event);
    fuzz::drainEvents();
    return 0;
}
