#ifndef CRESCENDO_DSP_LIMITER_H
#define CRESCENDO_DSP_LIMITER_H

#include "dsp/Fixed.h"

namespace cr {

// Fixed-point lookahead-free fast-attack / smooth-release peak limiter
// targeting -0.3 dBFS ceiling in PCM24.
class Limiter {
public:
    Limiter();
    void reset();
    void process(qint32 *interleaved24, int frames);

private:
    qint32 envQ15_; // gain multiplier in Q15 (<= 32768)
};

} // namespace cr

#endif // CRESCENDO_DSP_LIMITER_H
