#include "platform/VolumeController.h"
#include "core/Settings.h"
#include <math.h>

namespace cr {

VolumeController &VolumeController::instance() {
    static VolumeController vc;
    return vc;
}

VolumeController::VolumeController()
    : QObject(0), level_(60), stepSize_(5), muted_(false), fadeQ15_(32768),
      sinkFn_(0), sinkCtx_(0) {
}

void VolumeController::loadFromSettings() {
    Settings &st = Settings::instance();
    level_ = qBound(0, st.volume, 100);
    stepSize_ = (st.volumeStep == 10) ? 10 : 5;
    muted_ = st.muted;
    emit volumeChanged(level_, muted_, false);
}

int VolumeController::level() const { return level_; }
bool VolumeController::isMuted() const { return muted_; }
int VolumeController::stepSize() const { return stepSize_; }

void VolumeController::setLevel(int level, bool showOverlay) {
    int clamped = qBound(0, level, 100);
    if (clamped == level_ && !(clamped > 0 && muted_)) return;
    if (clamped > 0 && muted_) {
        muted_ = false;
    }
    level_ = clamped;
    notifyAndPersist(showOverlay);
}

void VolumeController::stepUp(bool showOverlay) {
    if (muted_) {
        muted_ = false;
        if (level_ == 0) level_ = stepSize_;
    } else {
        level_ = qBound(0, level_ + stepSize_, 100);
    }
    notifyAndPersist(showOverlay);
}

void VolumeController::stepDown(bool showOverlay) {
    if (muted_) {
        notifyAndPersist(showOverlay);
        return;
    }
    level_ = qBound(0, level_ - stepSize_, 100);
    notifyAndPersist(showOverlay);
}

void VolumeController::setMuted(bool muted, bool showOverlay) {
    muted_ = muted;
    notifyAndPersist(showOverlay);
}

void VolumeController::toggleMute(bool showOverlay) {
    muted_ = !muted_;
    notifyAndPersist(showOverlay);
}

void VolumeController::setStepSize(int step) {
    int ns = (step == 10) ? 10 : 5;
    if (stepSize_ == ns) return;
    stepSize_ = ns;
    Settings::instance().volumeStep = stepSize_;
    Settings::instance().saveSoon(800);
}

void VolumeController::setFadeQ15(int fadeQ15) {
    fadeQ15_ = qBound(0, fadeQ15, 32768);
    if (sinkFn_) sinkFn_(sinkCtx_);
}

int VolumeController::fadeQ15() const { return fadeQ15_; }

void VolumeController::computeSplitVolume(int maxHw, int &outHw, int &outSwQ15) const {
    if (muted_ || level_ <= 0 || maxHw <= 0 || fadeQ15_ <= 0) {
        outHw = 0;
        outSwQ15 = 0;
        return;
    }
    double target = (double)level_ * (double)maxHw / 100.0;
    int hw = (int)ceil(target);
    if (hw < 1) hw = 1;
    if (hw > maxHw) hw = maxHw;
    double ratio = target / (double)hw;
    int sw = (int)(ratio * 32768.0 + 0.5);
    if (sw > 32768) sw = 32768;
    if (sw < 0) sw = 0;
    sw = (int)(((qint64)sw * (qint64)fadeQ15_) >> 15);
    outHw = hw;
    outSwQ15 = sw;
}

int VolumeController::effectiveQ15() const {
    if (muted_ || level_ <= 0 || fadeQ15_ <= 0) return 0;
    // Quadratic perceptual curve feels natural on headphone output.
    double lin = (double)level_ / 100.0;
    int q15 = (int)(lin * lin * 32768.0 + 0.5);
    if (q15 < 1 && level_ > 0) q15 = 1;
    if (q15 > 32768) q15 = 32768;
    return (int)(((qint64)q15 * (qint64)fadeQ15_) >> 15);
}

void VolumeController::registerSink(ApplyFn fn, void *ctx) {
    sinkFn_ = fn;
    sinkCtx_ = ctx;
    if (sinkFn_) sinkFn_(sinkCtx_);
}

void VolumeController::unregisterSink(void *ctx) {
    if (sinkCtx_ == ctx) {
        sinkFn_ = 0;
        sinkCtx_ = 0;
    }
}

void VolumeController::notifyAndPersist(bool showOverlay) {
    if (sinkFn_) sinkFn_(sinkCtx_);
    emit volumeChanged(level_, muted_, showOverlay);
    Settings &st = Settings::instance();
    st.volume = level_;
    st.muted = muted_;
    st.saveSoon(800);
}

} // namespace cr
