// Fuzzes the Java .properties parser (Properties::load(QIODevice*): escapes,
// \uXXXX, line continuations, key/value separators) and OptionConverter,
// without instantiating any appender: findAndSubst (${} substitution, incl.
// the circular-reference detection added upstream in 2688685) on every key,
// then the value converters the configurators apply to option values.
#include "fuzz_common.h"
#include "log4qt/helpers/properties.h"
#include "log4qt/helpers/optionconverter.h"
#include "log4qt/level.h"
#include <QBuffer>

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz::initApp();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    QByteArray bytes(reinterpret_cast<const char *>(data), static_cast<qsizetype>(size));
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::ReadOnly))
        return 0;
    Log4Qt::Properties properties;
    properties.load(&buffer);

    const QStringList keys = properties.propertyNames();
    for (const QString &key : keys)
    {
        const QString value = Log4Qt::OptionConverter::findAndSubst(properties, key);
        bool ok = false;
        (void)Log4Qt::OptionConverter::toBoolean(value, &ok);
        (void)Log4Qt::OptionConverter::toFileSize(value, &ok);
        (void)Log4Qt::OptionConverter::toInt(value, &ok);
        (void)Log4Qt::OptionConverter::toLevel(value, &ok);
        (void)Log4Qt::OptionConverter::toTarget(value, &ok);
        (void)Log4Qt::OptionConverter::toEncoding(value, &ok);
        (void)Log4Qt::OptionConverter::classNameJavaToCpp(value);
        (void)properties.property(key, QStringLiteral("default"));
    }
    fuzz::drainEvents();
    return 0;
}
