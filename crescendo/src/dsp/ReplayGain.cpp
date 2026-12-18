#include "dsp/ReplayGain.h"
#include <math.h>

namespace cr {

ReplayGain::ReplayGain() : gainQ15_(32768) {}

void ReplayGain::configure(Settings::ReplayGainMode mode, const ReplayGainInfo &info) {
    gainQ15_ = 32768;
    if (mode == Settings::RgOff) return;

    float gainDb = 0.0f;
    float peak = 1.0f;
    bool active = false;

    if (mode == Settings::RgAlbum && info.hasAlbum) {
        gainDb = info.albumGainDb;
        peak = info.albumPeak > 0.0f ? info.albumPeak : 1.0f;
        active = true;
    } else if (info.hasTrack) {
        gainDb = info.trackGainDb;
        peak = info.trackPeak > 0.0f ? info.trackPeak : 1.0f;
        active = true;
    } else if (info.hasAlbum) {
        gainDb = info.albumGainDb;
        peak = info.albumPeak > 0.0f ? info.albumPeak : 1.0f;
        active = true;
    }
    if (!active) return;

    double lin = pow(10.0, (double)gainDb / 20.0);
    // Anti-clip protection using stored peak
    if (peak > 0.0f && lin * (double)peak > 0.98) {
        lin = 0.98 / (double)peak;
    }
    if (lin > 4.0) lin = 4.0;
    if (lin < 0.05) lin = 0.05;
    gainQ15_ = (qint32)(lin * 32768.0 + 0.5);
}

void ReplayGain::process(qint32 *interleaved24, int frames) {
    if (gainQ15_ == 32768 || frames <= 0) return;
    int n = frames * 2;
    qint32 g = gainQ15_;
    for (int i = 0; i < n; ++i) {
        interleaved24[i] = mulQ15(interleaved24[i], g);
    }
}

} // namespace cr
