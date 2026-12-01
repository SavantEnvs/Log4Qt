// Shared per-input driver for the three config harnesses (property, json, xml).
//
// Every input starts from the same state. Besides the logger repository
// (LogManager::resetConfiguration()), a config can change process-global
// settings that resetConfiguration() leaves alone; those are captured once in
// LLVMFuzzerInitialize and restored after every input:
//   threshold, watchThisFile, filterRules (QLoggingCategory), messagePattern
//   (qSetMessagePattern), the global HeaderFooterProvider, and the
//   ConfiguratorHelper's current config file and its QFileSystemWatcher.
// Files: each input runs with its cwd in a per-process scratch dir; writes
// anywhere else fail (fuzz_fs_confine.cpp), and the scratch dir is emptied
// after the input, so appender files never outlive it.
#pragma once
#include "fuzz_common.h"
#include "log4qt/abstractlayout.h"
#include "log4qt/helpers/configuratorhelper.h"
#include "log4qt/level.h"
#include "log4qt/logger.h"
#include "log4qt/logmanager.h"
#include <QDir>
#include <QFile>
#include <cstdio>

namespace fuzz {

void confineSetScratch(const char *dir); // fuzz_fs_confine.cpp
void confineBegin();
void confineEnd();

struct ConfigDefaults
{
    Log4Qt::Level threshold;
    bool watchThisFile = false;
    QString filterRules;
    QString messagePattern;
    Log4Qt::HeaderFooterProviderSharedPtr headerFooter;
    QByteArray scratch;
    QByteArray origCwd;
};

inline ConfigDefaults &defaults()
{
    static ConfigDefaults d;
    return d;
}

inline void initConfig()
{
    initApp();
    ConfigDefaults &d = defaults();
    d.threshold = Log4Qt::LogManager::threshold();
    d.watchThisFile = Log4Qt::LogManager::watchThisFile();
    d.filterRules = Log4Qt::LogManager::filterRules();
    d.messagePattern = Log4Qt::LogManager::messagePattern();
    d.headerFooter = Log4Qt::AbstractLayout::globalHeaderFooterProvider();
    const char *tmp = getenv("TMPDIR");
    QByteArray tmpl = QByteArray(tmp && *tmp ? tmp : "/tmp") + "/log4qt_fuzz_scratch_XXXXXX";
    if (!mkdtemp(tmpl.data()))
    {
        perror("mkdtemp");
        abort();
    }
    char real[PATH_MAX];
    if (!realpath(tmpl.constData(), real))
    {
        perror("realpath");
        abort();
    }
    d.scratch = real;
    confineSetScratch(real);
    char cwd[PATH_MAX];
    d.origCwd = getcwd(cwd, sizeof cwd) ? cwd : "/";
}

// Runs one config input: configure(path) through `configure`, log two events,
// then restore every default listed above.
template <typename Configure>
inline void runConfig(const uint8_t *data, size_t size, const char *suffix, Configure configure)
{
    ConfigDefaults &d = defaults();
    const QString path = writeTemp(data, size, suffix);
    if (path.isEmpty())
        return;
    if (chdir(d.scratch.constData()) != 0)
        abort();
    confineBegin();
    if (configure(path))
    {
        Log4Qt::Logger::rootLogger()->info(QStringLiteral("fuzz root event"));
        Log4Qt::Logger::logger(QStringLiteral("fuzz.child"))->error(QStringLiteral("fuzz child event"));
    }
    Log4Qt::LogManager::resetConfiguration();
    Log4Qt::LogManager::setThreshold(d.threshold);
    Log4Qt::LogManager::setWatchThisFile(d.watchThisFile);
    Log4Qt::LogManager::setFilterRules(d.filterRules);
    Log4Qt::LogManager::setMessagePattern(d.messagePattern);
    Log4Qt::AbstractLayout::setGlobalHeaderFooterProvider(d.headerFooter);
    Log4Qt::ConfiguratorHelper::setConfigurationFile();
    drainEvents();
    confineEnd();
    if (chdir(d.origCwd.constData()) != 0)
        abort();
    QFile::remove(path);
    QDir scratch(QString::fromLocal8Bit(d.scratch));
    const auto entries = scratch.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System
                                               | QDir::NoDotAndDotDot);
    for (const QFileInfo &e : entries)
    {
        if (e.isDir() && !e.isSymLink())
            QDir(e.filePath()).removeRecursively();
        else
            QFile::remove(e.filePath());
    }
}

} // namespace fuzz
