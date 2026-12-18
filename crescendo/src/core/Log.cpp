#include "core/Log.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

namespace cr {

static QMutex g_logMutex;
static QString g_logDir;
static QString g_curPath;
static QString g_lastPath;
static QFile *g_logFile = 0;
static int g_infoBuffered = 0;
// QDateTime::toString() is expensive on ARM11 (locale-aware formatting). The
// second-resolution part of the timestamp is memoised and only re-formatted
// when the wall-clock second changes; the millisecond suffix is appended cheaply.
static QDateTime g_lastStamp;
static QString g_lastStampText;

void Log::init(const QString &logDir) {
    QMutexLocker lk(&g_logMutex);
    g_logDir = logDir;
    QDir d(logDir);
    if (!d.exists()) d.mkpath(QLatin1String("."));

    g_curPath = d.absoluteFilePath(QLatin1String("crescendo_current.log"));
    g_lastPath = d.absoluteFilePath(QLatin1String("crescendo_last.log"));

    if (QFile::exists(g_curPath)) {
        QFile::remove(g_lastPath);
        QFile::rename(g_curPath, g_lastPath);
    }

    if (g_logFile) {
        g_logFile->close();
        delete g_logFile;
        g_logFile = 0;
    }
    g_logFile = new QFile(g_curPath);
    g_infoBuffered = 0;
    if (!g_logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        delete g_logFile;
        g_logFile = 0;
    }
}

void Log::shutdown() {
    QMutexLocker lk(&g_logMutex);
    if (g_logFile) {
        g_logFile->flush();
        g_logFile->close();
        delete g_logFile;
        g_logFile = 0;
    }
}

void Log::info(const QString &msg)  { write(Info, msg); }
void Log::warn(const QString &msg)  { write(Warn, msg); }
void Log::error(const QString &msg) { write(Error, msg); }

void Log::write(Level lvl, const QString &msg) {
    QMutexLocker lk(&g_logMutex);
    const char *tag = (lvl == Error) ? "ERR" : (lvl == Warn ? "WRN" : "INF");
    QDateTime now = QDateTime::currentDateTime();
    if (g_lastStampText.isEmpty() || now.toTime_t() != g_lastStamp.toTime_t()) {
        g_lastStamp = now;
        g_lastStampText = now.toString(QLatin1String("yyyy-MM-dd hh:mm:ss"));
    }
    QString line = QString::fromLatin1("[%1.%2][%3] %4\n")
                       .arg(g_lastStampText)
                       .arg(now.time().msec(), 3, 10, QLatin1Char('0'))
                       .arg(QLatin1String(tag))
                       .arg(msg);
    if (g_logFile && g_logFile->isOpen()) {
        QByteArray utf8 = line.toUtf8();
        g_logFile->write(utf8);
        if (lvl != Info || ++g_infoBuffered >= 16) {
            g_logFile->flush();
            g_infoBuffered = 0;
        }
    }
}

QString Log::currentLogPath() {
    QMutexLocker lk(&g_logMutex);
    return g_curPath;
}

QString Log::lastLogPath() {
    QMutexLocker lk(&g_logMutex);
    return g_lastPath;
}

bool Log::exportLogs(const QString &destDir, QString *errOut) {
    QMutexLocker lk(&g_logMutex);
    QDir d(destDir);
    if (!d.exists() && !d.mkpath(QLatin1String("."))) {
        if (errOut) *errOut = QString::fromUtf8("无法创建日志导出目录");
        return false;
    }
    if (g_logFile) g_logFile->flush();

    QString stamp = QDateTime::currentDateTime().toString(QLatin1String("yyyyMMdd_hhmmss"));
    bool any = false;
    if (!g_curPath.isEmpty() && QFile::exists(g_curPath)) {
        QString dst = d.absoluteFilePath(QString::fromLatin1("crescendo_%1.log").arg(stamp));
        QFile::remove(dst);
        if (QFile::copy(g_curPath, dst)) any = true;
    }
    if (!g_lastPath.isEmpty() && QFile::exists(g_lastPath)) {
        QString dst = d.absoluteFilePath(QString::fromLatin1("crescendo_%1_prev.log").arg(stamp));
        QFile::remove(dst);
        if (QFile::copy(g_lastPath, dst)) any = true;
    }
    if (!any && errOut) {
        *errOut = QString::fromUtf8("未找到可导出的日志文件");
    }
    return any;
}

} // namespace cr
