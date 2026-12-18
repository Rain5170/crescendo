#ifndef CRESCENDO_LIBRARY_TAGREADER_H
#define CRESCENDO_LIBRARY_TAGREADER_H

#include "library/Track.h"
#include <QByteArray>
#include <QString>

namespace cr {

class TagReader {
public:
    static bool readTrack(const QString &path, TrackInfo &out, QByteArray *coverOut = 0);
    static QString findFolderCover(const QString &folderPath);
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_TAGREADER_H
