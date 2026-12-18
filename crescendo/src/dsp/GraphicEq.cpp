#include "dsp/GraphicEq.h"

namespace cr {

static const int kCentersHz[GraphicEq::NumBands] = {
    60, 150, 400, 1000, 2400, 6000, 15000
};

GraphicEq::GraphicEq() : sampleRate_(44100) {
    for (int i = 0; i < NumBands; ++i) {
        gainsDb_[i] = 0;
        bands_[i].setIdentity();
    }
}

int GraphicEq::bandCenterHz(int band) {
    if (band < 0 || band >= NumBands) return 1000;
    return kCentersHz[band];
}

void GraphicEq::setSampleRate(int hz) {
    int sr = hz > 0 ? hz : 44100;
    if (sr != sampleRate_) {
        sampleRate_ = sr;
        for (int i = 0; i < NumBands; ++i) rebuildBand(i);
    }
}

void GraphicEq::reset() {
    for (int i = 0; i < NumBands; ++i) bands_[i].reset();
}

void GraphicEq::rebuildBand(int band) {
    if (band < 0 || band >= NumBands) return;
    int g = gainsDb_[band];
    if (g == 0) {
        bands_[band].setIdentity();
    } else {
        bands_[band].configure(Biquad::Peaking, (double)kCentersHz[band], (double)g, 1.414, sampleRate_);
    }
}

void GraphicEq::setBandGainDb(int band, int gainDb) {
    if (band < 0 || band >= NumBands) return;
    int clamped = qBound(-12, gainDb, 12);
    if (gainsDb_[band] != clamped) {
        gainsDb_[band] = clamped;
        rebuildBand(band);
    }
}

void GraphicEq::setAllGains(const int gainsDb[NumBands]) {
    if (!gainsDb) return;
    for (int i = 0; i < NumBands; ++i) {
        setBandGainDb(i, gainsDb[i]);
    }
}

int GraphicEq::bandGainDb(int band) const {
    if (band < 0 || band >= NumBands) return 0;
    return gainsDb_[band];
}

bool GraphicEq::isNeutral() const {
    for (int i = 0; i < NumBands; ++i) {
        if (gainsDb_[i] != 0) return false;
    }
    return true;
}

void GraphicEq::magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const {
    num2 = 1.0;
    den2 = 1.0;
    for (int i = 0; i < NumBands; ++i) {
        if (!bands_[i].isIdentity()) {
            double bn2 = 1.0, bd2 = 1.0;
            bands_[i].magnitudeSq(c1, s1, c2, s2, bn2, bd2);
            num2 *= bn2;
            den2 *= bd2;
        }
    }
}

double GraphicEq::magnitudeDb(double freqHz) const {
    double sum = 0.0;
    for (int i = 0; i < NumBands; ++i) {
        sum += bands_[i].magnitudeDb(freqHz, sampleRate_);
    }
    return sum;
}

void GraphicEq::process(qint32 *interleaved24, int frames) {
    if (frames <= 0 || !interleaved24) return;
    for (int i = 0; i < NumBands; ++i) {
        if (!bands_[i].isIdentity()) {
            bands_[i].processStereo(interleaved24, frames);
        }
    }
}

} // namespace cr
