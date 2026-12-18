#include "core/Session.h"
#include <QDataStream>
#include <QFile>

namespace cr {

static const quint32 kSessionMagic = 0x43525332; // 'CRS2'
static const quint32 kSessionVersion = 1;

bool SessionState::save(const QString &filePath) const {
    static QString s_lastPath;
    static int s_lastCount = -1;
    static int s_lastIdx = -1;
    static qint64 s_lastPosSec = -1;
    static int s_lastMode = -1;
    static QString s_lastCurTrack;

    qint64 posSec = positionMs / 1000LL;
    QString curTrack = (queueIndex >= 0 && queueIndex < queuePaths.size()) ? queuePaths[queueIndex] : QString();
    if (s_lastPath == filePath && s_lastCount == queuePaths.size() &&
        s_lastIdx == queueIndex && s_lastPosSec == posSec &&
        s_lastMode == playbackMode && s_lastCurTrack == curTrack &&
        QFile::exists(filePath)) {
        return true;
    }

    QString tmp = filePath + QLatin1String(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly)) return false;
    QDataStream out(&f);
    out.setVersion(QDataStream::Qt_4_6);
    out << kSessionMagic << kSessionVersion;
    out << queuePaths << (qint32)queueIndex << (qint64)positionMs << (qint32)playbackMode;
    f.flush();
    f.close();
    if (out.status() != QDataStream::Ok) {
        QFile::remove(tmp);
        return false;
    }
    QFile::remove(filePath);
    if (!QFile::rename(tmp, filePath)) {
        QFile::remove(tmp);
        return false;
    }
    s_lastPath = filePath;
    s_lastCount = queuePaths.size();
    s_lastIdx = queueIndex;
    s_lastPosSec = posSec;
    s_lastMode = playbackMode;
    s_lastCurTrack = curTrack;
    return true;
}

bool SessionState::load(const QString &filePath) {
    valid = false;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QDataStream in(&f);
    in.setVersion(QDataStream::Qt_4_6);
    quint32 magic = 0, ver = 0;
    in >> magic >> ver;
    if (magic != kSessionMagic || ver != kSessionVersion) return false;
    qint32 idx = 0, mode = 0;
    qint64 pos = 0;
    in >> queuePaths >> idx >> pos >> mode;
    if (in.status() != QDataStream::Ok) return false;
    queueIndex = idx;
    positionMs = pos;
    playbackMode = mode;
    valid = !queuePaths.isEmpty();
    return valid;
}

} // namespace cr
