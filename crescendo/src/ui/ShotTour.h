#ifndef CRESCENDO_UI_SHOTTOUR_H
#define CRESCENDO_UI_SHOTTOUR_H

#include <QString>

namespace cr {

class AppShell;
class AppController;

class ShotTour {
public:
    static int run(AppShell *shell, AppController *ctrl, const QString &outDir);
};

} // namespace cr

#endif // CRESCENDO_UI_SHOTTOUR_H
