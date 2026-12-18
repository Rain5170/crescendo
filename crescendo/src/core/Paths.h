#ifndef CRESCENDO_CORE_PATHS_H
#define CRESCENDO_CORE_PATHS_H

#include <QString>
#include <QStringList>

namespace cr {

class Paths {
public:
    static void init(const QString &overrideDataDir = QString(),
                     const QString &overrideMusicDir = QString());

    static QString dataDir();
    static QString logsDir();
    static QString logExportDir();
    static QString coversDir();
    static QString playlistsDir();
    static QString calibrationDir();
    static QString settingsFile();
    static QString indexFile();
    static QString statsFile();
    static QString sessionFile();

    static QStringList defaultMusicRoots();
    static QString musicDirOverride();
};

} // namespace cr

#endif // CRESCENDO_CORE_PATHS_H
