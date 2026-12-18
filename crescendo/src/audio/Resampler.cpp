#include "audio/Resampler.h"
#include "dsp/Fixed.h"

#ifndef FIXED_POINT
#define FIXED_POINT
#endif
#ifndef OUTSIDE_SPEEX
#define OUTSIDE_SPEEX
#endif
#ifndef RANDOM_PREFIX
#define RANDOM_PREFIX cr_spx
#endif
#ifndef EXPORT
#define EXPORT
#endif

#include "speex_resampler.h"

namespace cr {

Resampler::Resampler() : state_(0), srcRate_(44100), dstRate_(44100) {}

Resampler::~Resampler() {
    if (state_) {
        speex_resampler_destroy(static_cast<SpeexResamplerState*>(state_));
        state_ = 0;
    }
}

bool Resampler::configure(int srcRate, int dstRate, int quality) {
    if (srcRate <= 0) srcRate = 44100;
    if (dstRate <= 0) dstRate = 44100;
    if (state_ && srcRate_ == srcRate && dstRate_ == dstRate) {
        return true;
    }
    if (state_) {
        speex_resampler_destroy(static_cast<SpeexResamplerState*>(state_));
        state_ = 0;
    }
    srcRate_ = srcRate;
    dstRate_ = dstRate;
    if (srcRate_ == dstRate_) return true;

    int err = 0;
    SpeexResamplerState *st = speex_resampler_init(2, (spx_uint32_t)srcRate_, (spx_uint32_t)dstRate_, quality, &err);
    if (!st || err != RESAMPLER_ERR_SUCCESS) {
        if (st) speex_resampler_destroy(st);
        return false;
    }
    speex_resampler_skip_zeros(st);
    state_ = st;
    return true;
}

void Resampler::reset() {
    if (state_) {
        speex_resampler_reset_mem(static_cast<SpeexResamplerState*>(state_));
    }
}

int Resampler::process(const qint32 *in24, int inFrames, qint32 *out24, int maxOutFrames) {
    if (!in24 || !out24 || inFrames <= 0 || maxOutFrames <= 0) return 0;
    if (srcRate_ == dstRate_ || !state_) {
        int n = qMin(inFrames, maxOutFrames);
        for (int i = 0; i < n * 2; ++i) out24[i] = in24[i];
        return n;
    }

    if (in16_.size() < inFrames * 2) in16_.resize(inFrames * 2);
    if (out16_.size() < maxOutFrames * 2) out16_.resize(maxOutFrames * 2);

    for (int i = 0; i < inFrames * 2; ++i) {
        in16_[i] = (qint16)pcm24ToInt16(in24[i]);
    }

    spx_uint32_t inLen = (spx_uint32_t)inFrames;
    spx_uint32_t outLen = (spx_uint32_t)maxOutFrames;
    speex_resampler_process_interleaved_int(
        static_cast<SpeexResamplerState*>(state_),
        in16_.constData(), &inLen,
        out16_.data(), &outLen);

    int nOut = (int)outLen;
    for (int i = 0; i < nOut * 2; ++i) {
        out24[i] = ((qint32)out16_[i]) << 8;
    }
    return nOut;
}

} // namespace cr
