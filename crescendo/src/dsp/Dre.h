#ifndef CRESCENDO_DSP_DRE_H
#define CRESCENDO_DSP_DRE_H

#include "dsp/Biquad.h"

namespace cr {

// 3-level fixed-point Dynamic Range / Harmonic Exciter (0=Off, 1..3).
class Dre {
public:
    Dre();

    void setSampleRate(int hz);
    void setLevel(int level); // 0..3
    int level() const { return level_; }
    void reset();

    void process(qint32 *interleaved24, int frames);

private:
    void rebuild();

    int sampleRate_;
    int level_;
    qint32 driveQ15_;
    qint32 mixQ15_;
    Biquad hp_;
    Biquad shelf_;
};

} // namespace cr

#endif // CRESCENDO_DSP_DRE_H
