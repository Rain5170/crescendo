#ifndef CRESCENDO_DSP_DSPCHAIN_H
#define CRESCENDO_DSP_DSPCHAIN_H

#include "dsp/Fixed.h"
#include "dsp/ReplayGain.h"
#include "dsp/GraphicEq.h"
#include "dsp/ParametricEq.h"
#include "dsp/Calibration.h"
#include "dsp/Dre.h"
#include "dsp/Hrtf.h"
#include "dsp/Limiter.h"

namespace cr {

// Central fixed-point DSP pipeline.
// Order: ReplayGain -> (GEQ7 | PEQ10) -> Calibration -> DRE -> HRTF -> Limiter -> int16.
class DspChain {
public:
    DspChain();

    void setSampleRate(int hz);
    void reset();

    void setMasterEnabled(bool on) { masterEnabled_ = on; }
    bool masterEnabled() const { return masterEnabled_; }

    void setReplayGain(Settings::ReplayGainMode mode, const ReplayGainInfo &info);
    void syncFromSettings();

    GraphicEq &graphicEq() { return geq_; }
    const GraphicEq &graphicEq() const { return geq_; }
    ParametricEq &parametricEq() { return peq_; }
    const ParametricEq &parametricEq() const { return peq_; }
    Calibration &calibration() { return calib_; }
    const Calibration &calibration() const { return calib_; }
    Dre &dre() { return dre_; }
    Hrtf &hrtf() { return hrtf_; }

    void setEqMode(int mode) { eqMode_ = mode; }
    int eqMode() const { return eqMode_; }
    void setCalibrationEnabled(bool on) { calibEnabled_ = on; }
    bool calibrationEnabled() const { return calibEnabled_; }

    // Smart EQ (mood channel auto EQ): active state & snapshot for UI readout.
    void applyMoodEqForPath(const QString &path);
    bool smartActive() const { return smartActive_; }
    int smartChannel() const { return smartChannel_; }
    int smartGain(int band) const {
        return (band >= 0 && band < GraphicEq::NumBands) ? smartGains_[band] : 0;
    }

    // Returns true if no processing modifies samples (16-bit 44.1kHz bit-exact path).
    bool isBitExactBypass() const;

    // Process PCM24 in-place and write clamped stereo int16 to out16.
    void processToInt16(qint32 *interleaved24, int frames, qint16 *out16);

private:
    int sampleRate_;
    bool masterEnabled_;
    int eqMode_; // 0=GEQ7, 1=PEQ10, 2=Smart
    bool calibEnabled_;
    QString loadedCalibPath_;
    bool smartActive_;
    int smartChannel_;
    int smartGains_[GraphicEq::NumBands];

    ReplayGain rg_;
    GraphicEq geq_;
    ParametricEq peq_;
    Calibration calib_;
    Dre dre_;
    Hrtf hrtf_;
    Limiter limiter_;
};

} // namespace cr

#endif // CRESCENDO_DSP_DSPCHAIN_H
