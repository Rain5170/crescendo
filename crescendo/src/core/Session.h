#ifndef CRESCENDO_CORE_SESSION_H
#define CRESCENDO_CORE_SESSION_H

#include <QString>
#include <QStringList>

namespace cr {

struct SessionState {
    QStringList queuePaths;
    int queueIndex;
    qint64 positionMs;
    int playbackMode;
    bool valid;

    SessionState() : queueIndex(0), positionMs(0), playbackMode(0), valid(false) {}

    bool save(const QString &filePath) const;
    bool load(const QString &filePath);
};

} // namespace cr

#endif // CRESCENDO_CORE_SESSION_H
