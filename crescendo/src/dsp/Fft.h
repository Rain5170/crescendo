#ifndef CRESCENDO_DSP_FFT_H
#define CRESCENDO_DSP_FFT_H

#include <QtGlobal>

namespace cr {

// Fixed-point 256-point radix-2 FFT producing 32 spectrum bars (0..255).
class FixedFft {
public:
    enum { N = 256, Bands = 32 };

    static void computeBands(const qint16 *interleavedStereo, int frames, quint8 *outBands32);
};

} // namespace cr

#endif // CRESCENDO_DSP_FFT_H
