#ifndef CRESCENDO_DSP_HRTF_H
#define CRESCENDO_DSP_HRTF_H

#include "dsp/Fixed.h"

namespace cr {

// Fixed-point binaural spatial audio crossfeed + early reflections.
// Presets: 0=Off, 1=Near, 2=Room, 3=Hall, 4=Custom(width, azimuth, reverb).
class Hrtf {
public:
    Hrtf();

    void setSampleRate(int hz);
    void configure(int preset, int widthPct, int azimuthDeg, int reverbPct);
    int preset() const { return preset_; }
    void reset();

    void process(qint32 *interleaved24, int frames);

private:
    enum {
        ItdRingSize = 64,
        ItdMask = 63,
        ReflRingSize = 2048,
        ReflMask = 2047
    };

    void rebuild();

    int sampleRate_;
    int preset_;
    int widthPct_;
    int azimuthDeg_;
    int reverbPct_;

    // Precomputed Q15 / integer parameters
    int itdDelaySamples_;
    qint32 lpAlphaQ15_;
    qint32 crossGainQ15_;
    qint32 sideGainQ15_;
    qint32 reverbGainQ15_;
    int reflTap1_;
    int reflTap2_;

    // State buffers
    qint32 itdL_[ItdRingSize];
    qint32 itdR_[ItdRingSize];
    int itdWrite_;
    qint32 lpStateL_;
    qint32 lpStateR_;

    qint32 reflL_[ReflRingSize];
    qint32 reflR_[ReflRingSize];
    int reflWrite_;
};

} // namespace cr

#endif // CRESCENDO_DSP_HRTF_H
