#include "platform/Orientation.h"
#include <QWidget>

namespace cr {

void Orientation::apply(QWidget *topLevel, Settings::OrientMode mode) {
    if (!topLevel) return;
#ifdef __SYMBIAN32__
    topLevel->setAttribute(Qt::WA_AutoOrientation, false);
    topLevel->setAttribute(Qt::WA_LockPortraitOrientation, false);
    topLevel->setAttribute(Qt::WA_LockLandscapeOrientation, false);
    if (mode == Settings::OrientPortrait) {
        topLevel->setAttribute(Qt::WA_LockPortraitOrientation, true);
    } else if (mode == Settings::OrientLandscape) {
        topLevel->setAttribute(Qt::WA_LockLandscapeOrientation, true);
    } else {
        topLevel->setAttribute(Qt::WA_AutoOrientation, true);
    }
#else
    if (mode == Settings::OrientPortrait && topLevel->width() > topLevel->height()) {
        topLevel->resize(topLevel->height(), topLevel->width());
    } else if (mode == Settings::OrientLandscape && topLevel->height() > topLevel->width()) {
        topLevel->resize(topLevel->height(), topLevel->width());
    }
#endif
}

} // namespace cr
