#ifndef CRESCENDO_DSP_PARAMETRICEQ_H
#define CRESCENDO_DSP_PARAMETRICEQ_H

#include "dsp/Biquad.h"

namespace cr {

struct PeqBandSpec {
    Biquad::Type type;
    double freqHz;
    double gainDb;
    double q;
    bool enabled;

    PeqBandSpec()
        : type(Biquad::Peaking), freqHz(1000.0), gainDb(0.0), q(1.0), enabled(true) {}
    bool operator==(const PeqBandSpec &o) const {
        double df = freqHz - o.freqHz;
        double dg = gainDb - o.gainDb;
        double dq = q - o.q;
        return type == o.type && enabled == o.enabled &&
               df > -1e-6 && df < 1e-6 &&
               dg > -1e-6 && dg < 1e-6 &&
               dq > -1e-6 && dq < 1e-6;
    }
    bool operator!=(const PeqBandSpec &o) const { return !(*this == o); }
};

// 10-band Parametric Equalizer with Q15 preamp.
class ParametricEq {
public:
    enum { MaxBands = 10 };

    ParametricEq();

    void setSampleRate(int hz);
    void reset();
    void clear();

    void setPreampDb(double db);
    double preampDb() const { return preampDb_; }

    void setBandCount(int count);
    int bandCount() const { return count_; }
    void setBand(int index, const PeqBandSpec &spec);
    const PeqBandSpec &band(int index) const { return specs_[index]; }

    bool isNeutral() const;
    double magnitudeDb(double freqHz) const;
    void magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const;
    void process(qint32 *interleaved24, int frames);

private:
    void rebuildBand(int index);

    int sampleRate_;
    int count_;
    double preampDb_;
    qint32 preampQ15_;
    PeqBandSpec specs_[MaxBands];
    Biquad filters_[MaxBands];
};

} // namespace cr

#endif // CRESCENDO_DSP_PARAMETRICEQ_H
