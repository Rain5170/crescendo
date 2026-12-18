#include "dsp/Limiter.h"

namespace cr {

// -0.3 dBFS ceiling in PCM24: 8388608 * 10^(-0.3/20) ~= 8103800
static const qint32 kCeiling24 = 8103800;

Limiter::Limiter() : envQ15_(32768) {}

void Limiter::reset() {
    envQ15_ = 32768;
}

void Limiter::process(qint32 *interleaved24, int frames) {
    if (frames <= 0) return;
    qint32 g = envQ15_;
    for (int i = 0; i < frames; ++i) {
        qint32 l = interleaved24[i * 2];
        qint32 r = interleaved24[i * 2 + 1];
        qint32 al = l < 0 ? -l : l;
        qint32 ar = r < 0 ? -r : r;
        qint32 peak = al > ar ? al : ar;

        if (peak <= kCeiling24 && g >= 32768) {
            continue;
        }

        if (peak > kCeiling24) {
            // 32-bit unsigned division avoids 64-bit __aeabi_ldivmod on ARM11 (~4x faster)
            quint32 denom = (quint32)(peak >> 7);
            qint32 targetG = (denom > 0) ? (qint32)(((quint32)kCeiling24 << 8) / denom) : 0;
            if (targetG < g) {
                g = targetG; // instant attack to prevent clipping
            }
        } else {
            // Smooth release toward unity (32768)
            g += ((32768 - g) >> 10) + 1;
            if (g > 32768) g = 32768;
        }

        if (g < 32768) {
            l = mulQ15(l, g);
            r = mulQ15(r, g);
        }
        if (l > kCeiling24) l = kCeiling24; else if (l < -kCeiling24) l = -kCeiling24;
        if (r > kCeiling24) r = kCeiling24; else if (r < -kCeiling24) r = -kCeiling24;
        interleaved24[i * 2] = l;
        interleaved24[i * 2 + 1] = r;
    }
    envQ15_ = g;
}

} // namespace cr
