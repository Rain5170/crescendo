#include "platform/PerfProbe.h"

#ifdef __SYMBIAN32__
#include <e32std.h>
#else
#include <QTime>
#endif

namespace cr {

qint64 PerfProbe::monotonicUs() {
#ifdef __SYMBIAN32__
    // User::NTickCount() runs at ~1 ms resolution on EKA2 without needing hal.lib.
    return (qint64)User::NTickCount() * 1000LL;
#else
    static QTime t = QTime::currentTime();
    static bool started = false;
    if (!started) { t.start(); started = true; }
    return (qint64)t.elapsed() * 1000LL;
#endif
}

} // namespace cr
