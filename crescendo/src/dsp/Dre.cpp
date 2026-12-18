#include "dsp/Dre.h"

namespace cr {

Dre::Dre()
    : sampleRate_(44100), level_(0), driveQ15_(32768), mixQ15_(0) {
    rebuild();
}

void Dre::setSampleRate(int hz) {
    int sr = hz > 0 ? hz : 44100;
    if (sr != sampleRate_) {
        sampleRate_ = sr;
        rebuild();
    }
}

void Dre::setLevel(int level) {
    int nl = qBound(0, level, 3);
    if (nl != level_) {
        level_ = nl;
        rebuild();
    }
}

void Dre::reset() {
    hp_.reset();
    shelf_.reset();
}

void Dre::rebuild() {
    if (level_ <= 0) {
        mixQ15_ = 0;
        driveQ15_ = 32768;
        hp_.setIdentity();
        shelf_.setIdentity();
        return;
    }
    static const double kShelfDb[4] = { 0.0, 1.2, 2.2, 3.2 };
    static const qint32 kDrive[4]   = { 32768, 49152, 65536, 81920 }; // 1.0, 1.5, 2.0, 2.5
    static const qint32 kMix[4]     = { 0, 3932, 7209, 11141 };      // 0%, 12%, 22%, 34%

    driveQ15_ = kDrive[level_];
    mixQ15_ = kMix[level_];
    hp_.configure(Biquad::HighPass, 3600.0, 0.0, 0.707, sampleRate_);
    shelf_.configure(Biquad::HighShelf, 7500.0, kShelfDb[level_], 0.707, sampleRate_);
}

// Fixed-point soft saturator on PCM24 (1.0 == kPcm24One = 2^23):
// y = x * (3/2 - x^2 / 2) using 32-bit Q15 multiplies (no 64-bit __aeabi_lmul on ARM11).
static inline qint32 softSat24(qint32 x, qint32 driveQ15) {
    qint64 d64 = ((qint64)x * (qint64)driveQ15) >> 15;
    if (d64 > kPcm24Max) d64 = kPcm24Max;
    else if (d64 < kPcm24Min) d64 = kPcm24Min;
    qint32 d = (qint32)d64;
    qint32 d15 = d >> 8;
    qint32 d2  = (d15 * d15) >> 15;
    qint32 d3  = (d2 * d15) >> 15;
    return d + (d >> 1) - (d3 << 7);
}

void Dre::process(qint32 *interleaved24, int frames) {
    if (level_ <= 0 || frames <= 0 || !interleaved24) return;
    const qint32 drv = driveQ15_;
    const qint32 mix = mixQ15_;

    enum { kChunk = 256 };
    qint32 hfChunk[kChunk * 2];
    int pos = 0;
    while (pos < frames) {
        int n = frames - pos;
        if (n > kChunk) n = kChunk;
        qint32 *dst = interleaved24 + pos * 2;
        for (int i = 0; i < n * 2; ++i) hfChunk[i] = dst[i];
        hp_.processStereo(hfChunk, n);
        for (int i = 0; i < n * 2; ++i) {
            qint32 harm = softSat24(hfChunk[i], drv);
            dst[i] += (qint32)(((qint64)harm * (qint64)mix) >> 15);
        }
        pos += n;
    }

    shelf_.processStereo(interleaved24, frames);
}

} // namespace cr
