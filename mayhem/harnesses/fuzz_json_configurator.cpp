// Fuzzes JsonConfigurator::configure(const QString &configFilename): the config-file
// front end, then the shared PropertyConfigurator back end (Factory, appenders,
// layouts, filters, OptionConverter ${} substitution). Two events are logged so
// the configured layouts/appenders actually run. fuzz::runConfig restores the
// repository and every process-global setting a config can change after each
// input, and confines appender files to a scratch dir it empties
// (fuzz_config_common.h).
#include "fuzz_config_common.h"
#include "log4qt/jsonconfigurator.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzz::initConfig();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    fuzz::runConfig(data, size, ".json", [](const QString &path) {
        return Log4Qt::JsonConfigurator::configure(path);
    });
    return 0;
}
