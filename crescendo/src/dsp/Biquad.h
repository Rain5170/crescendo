#ifndef CRESCENDO_DSP_BIQUAD_H
#define CRESCENDO_DSP_BIQUAD_H

#include "dsp/Fixed.h"

namespace cr {

// Fixed-point Direct Form I stereo biquad filter.
// Coefficients use Q27 (1 << 27 = 134,217,728; range [-16, +16)) so +12 dB
// peaking/shelf coefficients never overflow int32_t, while 64-bit MAC preserves
// < 0.01 dB precision across 20 Hz..20 kHz. Zero floating-point in process().
class Biquad {
public:
    enum Type {
        Identity = 0,
        Peaking,
        LowShelf,
        HighShelf,
        LowPass,
        HighPass
    };

    Biquad();

    void reset();
    void setIdentity();
    void configure(Type type, double freqHz, double gainDb, double q, int sampleRate);

    bool isIdentity() const { return identity_; }

    // Analytical magnitude response in dB (computed from cached coefficients; UI/tests only).
    double magnitudeDb(double freqHz, int sampleRate) const;
    void magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const;

    // Process interleaved stereo PCM24 samples in-place (fixed-point Q27 DF1).
    void processStereo(qint32 *interleaved24, int frames);
    qint32 processLeft(qint32 x);
    qint32 processRight(qint32 x);

private:
    void setNormalizedCoeffs(double b0, double b1, double b2, double a1, double a2);

    bool identity_;
    qint32 b0_, b1_, b2_, a1_, a2_, na1_, na2_; // Q27 (na = -a for pure SMLAL MACs)
    double fb0_, fb1_, fb2_, fa1_, fa2_;

    // DF1 state per channel
    qint32 lx1_, lx2_, ly1_, ly2_;
    qint32 rx1_, rx2_, ry1_, ry2_;
};

} // namespace cr

#endif // CRESCENDO_DSP_BIQUAD_H
