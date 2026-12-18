#include "dsp/ParametricEq.h"

namespace cr {

ParametricEq::ParametricEq()
    : sampleRate_(44100), count_(MaxBands), preampDb_(0.0), preampQ15_(32768) {
    clear();
}

void ParametricEq::clear() {
    preampDb_ = 0.0;
    preampQ15_ = 32768;
    count_ = MaxBands;
    for (int i = 0; i < MaxBands; ++i) {
        specs_[i] = PeqBandSpec();
        specs_[i].gainDb = 0.0;
        filters_[i].setIdentity();
    }
}

void ParametricEq::setSampleRate(int hz) {
    int sr = hz > 0 ? hz : 44100;
    if (sr != sampleRate_) {
        sampleRate_ = sr;
        for (int i = 0; i < count_; ++i) rebuildBand(i);
    }
}

void ParametricEq::reset() {
    for (int i = 0; i < MaxBands; ++i) filters_[i].reset();
}

void ParametricEq::setPreampDb(double db) {
    if (db < -24.0) db = -24.0;
    if (db > 12.0) db = 12.0;
    if (fabs(db - preampDb_) < 1e-6) return;
    preampDb_ = db;
    preampQ15_ = (fabs(db) < 1e-4) ? 32768 : dbToQ15((float)db);
}

void ParametricEq::setBandCount(int count) {
    if (count_ == qBound(0, count, (int)MaxBands)) return;
    count_ = qBound(0, count, (int)MaxBands);
    for (int i = count_; i < MaxBands; ++i) rebuildBand(i);
}

void ParametricEq::rebuildBand(int index) {
    if (index < 0 || index >= MaxBands) return;
    const PeqBandSpec &s = specs_[index];
    if (!s.enabled || index >= count_) {
        filters_[index].setIdentity();
    } else {
        filters_[index].configure(s.type, s.freqHz, s.gainDb, s.q, sampleRate_);
    }
}

void ParametricEq::setBand(int index, const PeqBandSpec &spec) {
    if (index < 0 || index >= MaxBands) return;
    if (specs_[index] == spec) return;
    specs_[index] = spec;
    rebuildBand(index);
}

bool ParametricEq::isNeutral() const {
    if (preampQ15_ != 32768) return false;
    for (int i = 0; i < count_; ++i) {
        if (!filters_[i].isIdentity()) return false;
    }
    return true;
}

void ParametricEq::magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const {
    num2 = 1.0;
    den2 = 1.0;
    for (int i = 0; i < count_; ++i) {
        if (!filters_[i].isIdentity()) {
            double bn2 = 1.0, bd2 = 1.0;
            filters_[i].magnitudeSq(c1, s1, c2, s2, bn2, bd2);
            num2 *= bn2;
            den2 *= bd2;
        }
    }
}

double ParametricEq::magnitudeDb(double freqHz) const {
    double sum = preampDb_;
    for (int i = 0; i < count_; ++i) {
        sum += filters_[i].magnitudeDb(freqHz, sampleRate_);
    }
    return sum;
}

void ParametricEq::process(qint32 *interleaved24, int frames) {
    if (frames <= 0 || !interleaved24) return;
    if (preampQ15_ != 32768) {
        int n = frames * 2;
        qint32 g = preampQ15_;
        for (int i = 0; i < n; ++i) {
            qint64 v = ((qint64)interleaved24[i] * (qint64)g) >> 15;
            if (v > ((1LL << 29) - 1)) v = ((1LL << 29) - 1);
            if (v < -((1LL << 29) - 1)) v = -((1LL << 29) - 1);
            interleaved24[i] = (qint32)v;
        }
    }
    for (int i = 0; i < count_; ++i) {
        if (!filters_[i].isIdentity()) {
            filters_[i].processStereo(interleaved24, frames);
        }
    }
}

} // namespace cr
