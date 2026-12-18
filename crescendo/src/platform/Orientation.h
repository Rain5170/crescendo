#ifndef CRESCENDO_PLATFORM_ORIENTATION_H
#define CRESCENDO_PLATFORM_ORIENTATION_H

#include "core/Settings.h"

class QWidget;

namespace cr {

class Orientation {
public:
    static void apply(QWidget *topLevel, Settings::OrientMode mode);
};

} // namespace cr

#endif // CRESCENDO_PLATFORM_ORIENTATION_H
