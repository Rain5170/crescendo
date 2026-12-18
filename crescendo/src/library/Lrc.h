#ifndef CRESCENDO_LIBRARY_LRC_H
#define CRESCENDO_LIBRARY_LRC_H

#include <QString>
#include <QVector>

namespace cr {

struct LrcLine {
    qint64 timeMs;
    QString text;
    LrcLine() : timeMs(0) {}
    LrcLine(qint64 ms, const QString &t) : timeMs(ms), text(t) {}
};

class LrcParser {
public:
    static QString findSidecarLrc(const QString &audioPath);
    static QVector<LrcLine> parseFile(const QString &lrcPath);
    static int activeLineIndex(const QVector<LrcLine> &lines, qint64 posMs);
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_LRC_H
