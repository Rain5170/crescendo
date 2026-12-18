#ifndef CRESCENDO_LIBRARY_M3U_H
#define CRESCENDO_LIBRARY_M3U_H

#include <QString>
#include <QStringList>

namespace cr {

class M3uCodec {
public:
    static QStringList importFile(const QString &m3uPath);
    static bool exportFile(const QString &m3uPath, const QStringList &trackPaths, const QStringList &titles = QStringList());
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_M3U_H
