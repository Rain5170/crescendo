#ifndef CRESCENDO_LIBRARY_CUE_H
#define CRESCENDO_LIBRARY_CUE_H

#include <QString>
#include <QVector>
#include "library/Track.h"

namespace cr {

class CueParser {
public:
    static QVector<TrackInfo> parseFile(const QString &cuePath, qint64 audioDurationMs = -1);
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_CUE_H
