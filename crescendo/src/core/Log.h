#ifndef CRESCENDO_CORE_LOG_H
#define CRESCENDO_CORE_LOG_H

#include <QString>

namespace cr {

class Log {
public:
    enum Level {
        Info = 0,
        Warn = 1,
        Error = 2
    };

    static void init(const QString &logDir);
    static void shutdown();

    static void info(const QString &msg);
    static void warn(const QString &msg);
    static void error(const QString &msg);
    static void write(Level lvl, const QString &msg);

    static QString currentLogPath();
    static QString lastLogPath();
    static bool exportLogs(const QString &destDir, QString *errOut = 0);
};

} // namespace cr

#endif // CRESCENDO_CORE_LOG_H
