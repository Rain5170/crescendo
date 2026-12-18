#ifndef CRESCENDO_DSP_FIXED_H
#define CRESCENDO_DSP_FIXED_H

#include <QtGlobal>
#include <math.h>

namespace cr {

// Internal sample representation: signed 24-bit in 32-bit int ("PCM24").
// Full scale is +/- 2^23 (8388607 / -8388608), leaving ~8 bits of headroom
// before final limiting/conversion to int16.
static const qint32 kPcm24Max =  8388607;
static const qint32 kPcm24Min = -8388608;
static const qint32 kPcm24One =  8388608;

inline qint32 clamp24(qint64 x) {
    if (x > kPcm24Max) return kPcm24Max;
    if (x < kPcm24Min) return kPcm24Min;
    return (qint32)x;
}

inline qint16 clamp16(qint32 x) {
    if (x > 32767) return 32767;
    if (x < -32768) return -32768;
    return (qint16)x;
}

inline qint32 mulQ15(qint32 sample, qint32 gainQ15) {
    return (qint32)(((qint64)sample * (qint64)gainQ15) >> 15);
}

inline qint32 mulQ28(qint32 sample, qint32 coeffQ28) {
    return (qint32)(((qint64)sample * (qint64)coeffQ28) >> 28);
}

inline qint32 pcm24ToInt16(qint32 s) {
    if (s >= 0) s += 128;
    else        s -= 128;
    return clamp16(s >> 8);
}

inline qint32 dbToQ15(float db) {
    double lin = pow(10.0, (double)db / 20.0);
    qint64 q = (qint64)(lin * 32768.0 + 0.5);
    if (q < 0) q = 0;
    if (q > 0x3FFFFFFFLL) q = 0x3FFFFFFFLL;
    return (qint32)q;
}

} // namespace cr

#endif // CRESCENDO_DSP_FIXED_H
