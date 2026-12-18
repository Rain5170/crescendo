#ifndef CRESCENDO_PLATFORM_PERFPROBE_H
#define CRESCENDO_PLATFORM_PERFPROBE_H

#include <QtGlobal>

namespace cr {

class PerfProbe {
public:
    static qint64 monotonicUs();
};

} // namespace cr

#endif // CRESCENDO_PLATFORM_PERFPROBE_H
