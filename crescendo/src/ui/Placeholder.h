#ifndef CRESCENDO_UI_PLACEHOLDER_H
#define CRESCENDO_UI_PLACEHOLDER_H

#include <QPixmap>
#include <QString>

namespace cr {

class Placeholder {
public:
    static QPixmap albumArt(const QString &albumKey, int sizePx);
};

} // namespace cr

#endif // CRESCENDO_UI_PLACEHOLDER_H
