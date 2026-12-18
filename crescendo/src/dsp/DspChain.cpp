#include "dsp/DspChain.h"
#include "analysis/Mood.h"
#include "core/Log.h"
#include <QFileInfo>
#include <string.h>

namespace cr {

DspChain::DspChain()
    : sampleRate_(44100),
      masterEnabled_(true),
      eqMode_(0),
      calibEnabled_(false),
      smartActive_(false),
      smartChannel_(-1) {
    memset(smartGains_, 0, sizeof(smartGains_));
}

void DspChain::setSampleRate(int hz) {
    sampleRate_ = hz > 0 ? hz : 44100;
    geq_.setSampleRate(sampleRate_);
    peq_.setSampleRate(sampleRate_);
    calib_.setSampleRate(sampleRate_);
    dre_.setSampleRate(sampleRate_);
    hrtf_.setSampleRate(sampleRate_);
}

void DspChain::reset() {
    geq_.reset();
    peq_.reset();
    calib_.reset();
    dre_.reset();
    hrtf_.reset();
    limiter_.reset();
}

void DspChain::setReplayGain(Settings::ReplayGainMode mode, const ReplayGainInfo &info) {
    rg_.configure(mode, info);
}

void DspChain::syncFromSettings() {
    Settings &st = Settings::instance();
    masterEnabled_ = st.dspMaster;
    eqMode_ = qBound(0, st.eqMode, 2);
    if (st.analysisAutoEq) eqMode_ = 2;

    if (eqMode_ == 0) {
        smartActive_ = false;
        geq_.setAllGains(st.geqBands);
    } else if (eqMode_ == 1) {
        smartActive_ = false;
        peq_.setBandCount(ParametricEq::MaxBands);
        for (int i = 0; i < ParametricEq::MaxBands; ++i) {
            PeqBandSpec spec;
            spec.type = Biquad::Peaking;
            spec.freqHz = (double)st.peqFreq[i];
            spec.gainDb = (double)st.peqGain[i] / 10.0;
            spec.q = (double)st.peqQ[i] / 10.0;
            spec.enabled = true;
            peq_.setBand(i, spec);
        }
    }

    calibEnabled_ = st.calibrationEnabled;
    if (calibEnabled_ && !st.calibrationPath.isEmpty()) {
        if (loadedCalibPath_ != st.calibrationPath) {
            QString err;
            if (!calib_.loadFile(st.calibrationPath, &err)) {
                Log::warn(QLatin1String("DspChain: calibration load failed: ") + err);
                calib_.clear();
            }
            calib_.setSampleRate(sampleRate_);
            loadedCalibPath_ = st.calibrationPath;
        }
    } else if (!calibEnabled_ && calib_.isLoaded()) {
        if (st.calibrationPath.isEmpty()) {
            calib_.clear();
            loadedCalibPath_.clear();
        }
    }

    dre_.setLevel(st.dreLevel);
    hrtf_.configure(st.hrtfPreset, st.hrtfWidth, st.hrtfAzimuth, st.hrtfReverb);
}

void DspChain::applyMoodEqForPath(const QString &path) {
    Settings &st = Settings::instance();
    if (eqMode_ == 2 || st.analysisAutoEq) {
        eqMode_ = 2;
        const MoodPoint *m = path.isEmpty() ? 0 : MoodStore::instance().find(path);
        if (m) {
            smartActive_ = true;
            smartChannel_ = m->channel;
            st.smartEqChannel = m->channel;
            Mood::eqPreset(m->channel, smartGains_);
            geq_.setAllGains(smartGains_);
            Log::info(QString::fromLatin1("DspChain: smart EQ \"%1\" for %2")
                          .arg(Mood::channelName(m->channel), QFileInfo(path).fileName()));
            return;
        }
        smartActive_ = false;
        smartChannel_ = -1;
        st.smartEqChannel = -1;
        memset(smartGains_, 0, sizeof(smartGains_));
        geq_.setAllGains(smartGains_);
        return;
    }
    smartActive_ = false;
    smartChannel_ = -1;
    if (eqMode_ == 0) {
        geq_.setAllGains(st.geqBands);
    }
}

bool DspChain::isBitExactBypass() const {
    if (!rg_.isUnity()) return false;
    if (!masterEnabled_) return true;
    bool useGeq = (eqMode_ == 0 || eqMode_ == 2);
    bool eqNeutral = useGeq ? geq_.isNeutral() : peq_.isNeutral();
    bool calNeutral = (!calibEnabled_ || calib_.isNeutral());
    return eqNeutral && calNeutral && (dre_.level() == 0) && (hrtf_.preset() == 0);
}

void DspChain::processToInt16(qint32 *interleaved24, int frames, qint16 *out16) {
    if (frames <= 0 || !interleaved24 || !out16) return;

    if (isBitExactBypass()) {
        int n = frames * 2;
        for (int i = 0; i < n; ++i) {
            out16[i] = clamp16(interleaved24[i] >> 8);
        }
        return;
    }

    rg_.process(interleaved24, frames);
    if (masterEnabled_) {
        if (eqMode_ == 0 || eqMode_ == 2) geq_.process(interleaved24, frames);
        else                              peq_.process(interleaved24, frames);

        if (calibEnabled_ && calib_.isLoaded()) {
            calib_.process(interleaved24, frames);
        }
        dre_.process(interleaved24, frames);
        hrtf_.process(interleaved24, frames);
    }
    limiter_.process(interleaved24, frames);

    int n = frames * 2;
    for (int i = 0; i < n; ++i) {
        out16[i] = (qint16)pcm24ToInt16(interleaved24[i]);
    }
}

} // namespace cr
