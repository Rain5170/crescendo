#ifndef CRESCENDO_DSP_GRAPHICEQ_H
#define CRESCENDO_DSP_GRAPHICEQ_H

#include "dsp/Biquad.h"

namespace cr {

// 7-band ISO Graphic Equalizer (60, 150, 400, 1000, 2400, 6000, 15000 Hz, -12..+12 dB).
class GraphicEq {
public:
    enum { NumBands = 7 };

    GraphicEq();

    void setSampleRate(int hz);
    void reset();
    void setBandGainDb(int band, int gainDb);
    void setAllGains(const int gainsDb[NumBands]);
    int bandGainDb(int band) const;
    static int bandCenterHz(int band);

    bool isNeutral() const;
    double magnitudeDb(double freqHz) const;
    void magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const;
    void process(qint32 *interleaved24, int frames);

private:
    void rebuildBand(int band);

    int sampleRate_;
    int gainsDb_[NumBands];
    Biquad bands_[NumBands];
};

} // namespace cr

#endif // CRESCENDO_DSP_GRAPHICEQ_H
