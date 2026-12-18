#ifndef CRESCENDO_DSP_PRESETS_H
#define CRESCENDO_DSP_PRESETS_H

#include <QString>

namespace cr {

class DspPresets {
public:
    enum { Count = 6 };

    static QString name(int index);
    static void applyGeqPreset(int index, int outBands7[7]);
};

} // namespace cr

#endif // CRESCENDO_DSP_PRESETS_H
