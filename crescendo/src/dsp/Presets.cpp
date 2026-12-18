#include "dsp/Presets.h"

namespace cr {

static const int kPresets7[DspPresets::Count][7] = {
    {  0,  0,  0,  0,  0,  0,  0 }, // Flat
    {  6,  4,  1,  0,  0,  1,  2 }, // Bass
    {  2,  1,  0,  2,  3,  2,  1 }, // Pop
    {  4,  2, -1,  1,  3,  4,  3 }, // Rock
    { -2,  0,  2,  4,  3,  1,  0 }, // Vocal
    {  2,  1,  0,  0,  1,  3,  4 }  // Classical
};

QString DspPresets::name(int index) {
    static const char *const kNames[Count] = {
        "Flat", "Bass", "Pop", "Rock", "Vocal", "Classical"
    };
    if (index < 0 || index >= Count) return QLatin1String("Flat");
    return QLatin1String(kNames[index]);
}

void DspPresets::applyGeqPreset(int index, int outBands7[7]) {
    if (!outBands7) return;
    int idx = (index >= 0 && index < Count) ? index : 0;
    for (int i = 0; i < 7; ++i) outBands7[i] = kPresets7[idx][i];
}

} // namespace cr
