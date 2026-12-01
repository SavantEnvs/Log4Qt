// Fuzzes CronExpression: the Quartz-style field parser (ranges, steps, lists,
// month/day names) and the next-fire-time search, as DailyRollingFileAppender
// uses it for its cron rolling schedule.
#include "fuzz_common.h"
#include "log4qt/helpers/cronexpression.h"
#include <QDateTime>
#include <QTimeZone>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz::initApp();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const QString expr = QString::fromUtf8(reinterpret_cast<const char *>(data), static_cast<qsizetype>(size));
    const Log4Qt::CronExpression cron(expr);
    if (cron.isValid())
    {
        const QDateTime from(QDate(2024, 2, 28), QTime(23, 59, 30), QTimeZone::UTC);
        const QDateTime next = cron.nextFireTime(from);
        if (next.isValid())
            (void)cron.nextFireTime(next);
    }
    else
    {
        (void)cron.errorString();
    }
    fuzz::drainEvents();
    return 0;
}
