#include "core/Paths.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace cr {

static QString g_dataDir;
static QString g_musicOverride;

static bool ensureWritableDir(const QString &path) {
    QDir d(path);
    if (!d.exists() && !d.mkpath(QLatin1String("."))) return false;
    QString probe = d.absoluteFilePath(QLatin1String(".probe"));
    QFile f(probe);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.close();
    QFile::remove(probe);
    return true;
}

void Paths::init(const QString &overrideDataDir, const QString &overrideMusicDir) {
    g_musicOverride = overrideMusicDir;
    if (!overrideDataDir.isEmpty()) {
        g_dataDir = QDir(overrideDataDir).absolutePath();
        ensureWritableDir(g_dataDir);
    } else {
#ifdef __SYMBIAN32__
        if (QDir(QLatin1String("E:/")).exists() && ensureWritableDir(QLatin1String("E:/Crescendo"))) {
            g_dataDir = QLatin1String("E:/Crescendo");
        } else {
            g_dataDir = QLatin1String("C:/Data/Crescendo");
            ensureWritableDir(g_dataDir);
        }
#else
        QString base = QCoreApplication::applicationDirPath() + QLatin1String("/crescendo_data");
        g_dataDir = QDir(base).absolutePath();
        ensureWritableDir(g_dataDir);
#endif
    }

    QDir d(g_dataDir);
    d.mkpath(QLatin1String("logs"));
    d.mkpath(QLatin1String("covers"));
    d.mkpath(QLatin1String("playlists"));
    d.mkpath(QLatin1String("Calibration"));
    d.mkpath(QLatin1String("logs_export"));
}

QString Paths::dataDir() {
    if (g_dataDir.isEmpty()) init();
    return g_dataDir;
}

QString Paths::logsDir()        { return dataDir() + QLatin1String("/logs"); }
QString Paths::logExportDir()   { return dataDir() + QLatin1String("/logs_export"); }
QString Paths::coversDir()      { return dataDir() + QLatin1String("/covers"); }
QString Paths::playlistsDir()   { return dataDir() + QLatin1String("/playlists"); }
QString Paths::calibrationDir() { return dataDir() + QLatin1String("/Calibration"); }
QString Paths::settingsFile()   { return dataDir() + QLatin1String("/crescendo.ini"); }
QString Paths::indexFile()      { return dataDir() + QLatin1String("/library.idx"); }
QString Paths::statsFile()      { return dataDir() + QLatin1String("/stats.dat"); }
QString Paths::sessionFile()    { return dataDir() + QLatin1String("/session.dat"); }

QString Paths::musicDirOverride() { return g_musicOverride; }

QStringList Paths::defaultMusicRoots() {
    if (!g_musicOverride.isEmpty()) {
        QStringList r;
        r << QDir(g_musicOverride).absolutePath();
        return r;
    }
    QStringList r;
#ifdef __SYMBIAN32__
    static const char *const kSymbRoots[] = {
        "E:/Music",
        "E:/Muisc",
        "E:/Sounds/Digital",
        "E:/Sounds",
        "C:/Data/Sounds/Digital"
    };
    for (int i = 0; i < 5; ++i) {
        QString p = QLatin1String(kSymbRoots[i]);
        if (QDir(p).exists()) r << p;
    }
    QString zhMusic = QString::fromUtf8("E:/音乐");
    if (QDir(zhMusic).exists()) r << zhMusic;
    if (r.isEmpty()) {
        if (QDir(QLatin1String("E:/")).exists()) {
            QDir(QLatin1String("E:/")).mkpath(QLatin1String("Music"));
            r << QLatin1String("E:/Music");
        } else {
            r << QLatin1String("C:/Data/Sounds/Digital");
        }
    }
#else
    r << (dataDir() + QLatin1String("/music"));
#endif
    return r;
}

} // namespace cr
