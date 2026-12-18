#include "audio/SymbianStreamOutput.h"
#include "platform/VolumeController.h"
#include "core/Log.h"
#include <string.h>

namespace cr {

SymbianStreamOutput::SymbianStreamOutput(QObject *parent)
    : AudioOutputSink(parent),
      ring_(0),
      playing_(false),
      opening_(false),
      underruns_(0),
      curToken_(0),
      curElapsedFrames_(0),
      swGainQ15_(32768),
      needFadeIn_(false)
#ifdef __SYMBIAN32__
      , stream_(0),
      freeCount_(0)
#endif
{
#ifdef __SYMBIAN32__
    for (int i = 0; i < MaxBuffers; ++i) {
        pcmBuf_[i] = new qint16[BlockFrames * 2];
        memset(pcmBuf_[i], 0, BlockFrames * 2 * sizeof(qint16));
        bufEndElapsed_[i] = 0;
        bufToken_[i] = 0;
    }
    resetFreeBufs();
#endif
}

SymbianStreamOutput::~SymbianStreamOutput() {
    close();
#ifdef __SYMBIAN32__
    for (int i = 0; i < MaxBuffers; ++i) {
        delete[] pcmBuf_[i];
        pcmBuf_[i] = 0;
    }
#endif
}

void SymbianStreamOutput::resetFreeBufs() {
#ifdef __SYMBIAN32__
    freeCount_ = 0;
    for (int i = 0; i < MaxBuffers; ++i) freeBufs_[freeCount_++] = i;
#endif
}

int SymbianStreamOutput::takeFreeBuf() {
#ifdef __SYMBIAN32__
    if (freeCount_ <= 0) return -1;
    int idx = freeBufs_[0];
    for (int i = 1; i < freeCount_; ++i) freeBufs_[i - 1] = freeBufs_[i];
    --freeCount_;
    return idx;
#else
    return -1;
#endif
}

void SymbianStreamOutput::returnFreeBuf(int idx) {
#ifdef __SYMBIAN32__
    if (idx < 0 || idx >= MaxBuffers || freeCount_ >= MaxBuffers) return;
    freeBufs_[freeCount_++] = idx;
#else
    (void)idx;
#endif
}

bool SymbianStreamOutput::isFreeBuf(int idx) const {
#ifdef __SYMBIAN32__
    for (int i = 0; i < freeCount_; ++i) {
        if (freeBufs_[i] == idx) return true;
    }
#endif
    (void)idx;
    return false;
}

bool SymbianStreamOutput::open(PcmRing *ring, QString *errOut) {
    close();
    ring_ = ring;
#ifdef __SYMBIAN32__
    settings_.Query();
    settings_.iSampleRate = TMdaAudioDataSettings::ESampleRate44100Hz;
    settings_.iChannels = TMdaAudioDataSettings::EChannelsStereo;
    settings_.iFlags = TMdaAudioDataSettings::ENoNetworkRouting;
    settings_.iVolume = 0;

    TRAPD(err, {
        stream_ = CMdaAudioOutputStream::NewL(*this);
    });
    if (err != KErrNone || !stream_) {
        if (errOut) *errOut = QString::fromUtf8("音频流初始化失败 (%1)").arg(err);
        Log::error(QString::fromLatin1("SymbianStreamOutput::open failed: %1").arg(err));
        return false;
    }
    VolumeController::instance().registerSink(&SymbianStreamOutput::onVolumeHook, this);
    return true;
#else
    (void)errOut;
    return false;
#endif
}

void SymbianStreamOutput::close() {
    VolumeController::instance().unregisterSink(this);
    playing_ = false;
    opening_ = false;
    needFadeIn_ = false;
#ifdef __SYMBIAN32__
    freeCount_ = 0;
    if (stream_) {
        TRAP_IGNORE(stream_->Stop());
        delete stream_;
        stream_ = 0;
    }
#endif
}

void SymbianStreamOutput::start() {
#ifdef __SYMBIAN32__
    if (!stream_ || playing_ || opening_) return;
    opening_ = true;
    Log::info(QLatin1String("SymbianStreamOutput: opening audio stream"));
    TRAPD(err, stream_->Open(&settings_));
    if (err != KErrNone) {
        opening_ = false;
        Log::error(QString::fromLatin1("SymbianStreamOutput: Open leave=%1").arg(err));
        emit interrupted();
    }
#endif
}

void SymbianStreamOutput::pause() {
    playing_ = false;
    opening_ = false;
    needFadeIn_ = false;
#ifdef __SYMBIAN32__
    freeCount_ = 0;
    if (stream_) {
        TRAP_IGNORE(stream_->Stop());
    }
#endif
}

void SymbianStreamOutput::resume() {
    start();
}

void SymbianStreamOutput::onVolumeHook(void *ctx) {
    SymbianStreamOutput *self = static_cast<SymbianStreamOutput*>(ctx);
    if (self) self->applyVolume();
}

void SymbianStreamOutput::applyVolume() {
#ifdef __SYMBIAN32__
    if (!stream_) return;
    int maxHw = stream_->MaxVolume();
    int hw = 0, sw = 32768;
    VolumeController::instance().computeSplitVolume(maxHw, hw, sw);
    swGainQ15_ = sw;
    TRAP_IGNORE(stream_->SetVolume(hw));
#endif
}

// How many blocks to keep in the device queue. Shallow while the ring is
// nearly empty (queued blocks would simply be silence), deep once there is
// real audio to protect against GUI stalls.
int SymbianStreamOutput::targetQueueDepth() const {
    if (!ring_) return 2;
    int fill = ring_->availableRead();
    if (fill >= BlockFrames * 8) return MaxBuffers;   // ~0.55 s of slack
    if (fill >= BlockFrames * 3) return 4;
    return 2;
}

void SymbianStreamOutput::pumpQueue() {
#ifdef __SYMBIAN32__
    if (!stream_ || !playing_ || !ring_) return;
    int target = targetQueueDepth();
    int outstanding = MaxBuffers - freeCount_;
    while (outstanding < target) {
        int idx = takeFreeBuf();
        if (idx < 0) break;
        if (!writeNextBlock(idx)) {
            returnFreeBuf(idx);
            break;
        }
        ++outstanding;
    }
#endif
}

bool SymbianStreamOutput::writeNextBlock(int bufIdx) {
#ifdef __SYMBIAN32__
    if (!stream_ || !playing_ || !ring_) return false;
    qint16 *dst = pcmBuf_[bufIdx];
    // Read continues from wherever the ring is; the returned token/elapsed
    // describe the end of THIS block, and are only published to the engine
    // once the device actually finishes playing it, so the reported position
    // matches what is audible.
    int token = curToken_;
    qint64 elapsed = curElapsedFrames_;
    int got = ring_->read(dst, BlockFrames, &token, &elapsed);
    bufEndElapsed_[bufIdx] = elapsed;
    bufToken_[bufIdx] = token;

    // Declick: a starved block must not jump straight from full-scale audio to
    // digital silence. Ramp the tail of the real data down and the head of the
    // next block back up; that removes the click/pop that was audible in
    // extreme load. Only ~96 samples are touched.
    const int kFade = 96;
    if (needFadeIn_ && got > 0) {
        int n = qMin(got, kFade);
        for (int i = 0; i < n; ++i) {
            int g = (32768 * i) / n;
            int k = i * 2;
            dst[k]   = (qint16)(((qint32)dst[k]   * g) >> 15);
            dst[k + 1] = (qint16)(((qint32)dst[k + 1] * g) >> 15);
        }
        needFadeIn_ = false;
    }

    if (got < BlockFrames) {
        if (got == 0) ++underruns_;
        int n = qMin(got, kFade);
        for (int i = 0; i < n; ++i) {
            int g = (32768 * (n - i)) / n;   // ramp the last n samples down to 0
            int k = (got - n + i) * 2;
            dst[k]   = (qint16)(((qint32)dst[k]   * g) >> 15);
            dst[k + 1] = (qint16)(((qint32)dst[k + 1] * g) >> 15);
        }
        memset(dst + got * 2, 0, (size_t)(BlockFrames - got) * 2 * sizeof(qint16));
        needFadeIn_ = true;
    }

    int g = swGainQ15_;
    if (g <= 0) {
        memset(dst, 0, BlockFrames * 2 * sizeof(qint16));
    } else if (g < 32768) {
        int n = got * 2;
        for (int i = 0; i < n; ++i) {
            dst[i] = (qint16)(((qint32)dst[i] * g) >> 15);
        }
    }

    ptrs_[bufIdx].Set((const TUint8*)dst, BlockFrames * 2 * 2);
    TRAPD(err, stream_->WriteL(ptrs_[bufIdx]));
    if (err != KErrNone) {
        Log::warn(QString::fromLatin1("SymbianStreamOutput WriteL err=%1").arg(err));
        return false;
    }
    return true;
#else
    (void)bufIdx;
    return false;
#endif
}

#ifdef __SYMBIAN32__
void SymbianStreamOutput::MaoscOpenComplete(TInt aError) {
    opening_ = false;
    if (aError != KErrNone) {
        playing_ = false;
        Log::error(QString::fromLatin1("MaoscOpenComplete err=%1").arg(aError));
        emit interrupted();
        return;
    }
    if (stream_) {
        TRAP_IGNORE(stream_->SetAudioPropertiesL(TMdaAudioDataSettings::ESampleRate44100Hz,
                                                 TMdaAudioDataSettings::EChannelsStereo));
        applyVolume();
    }
    playing_ = true;
    resetFreeBufs();
    Log::info(QLatin1String("SymbianStreamOutput: stream open complete, playing"));
    pumpQueue();
}

void SymbianStreamOutput::MaoscBufferCopied(TInt aError, const TDesC8 &aBuffer) {
    if (!playing_) return;
    if (aError != KErrNone) {
        if (aError == KErrAbort || aError == KErrCancel) return;
        Log::warn(QString::fromLatin1("MaoscBufferCopied err=%1").arg(aError));
    }

    int idx = -1;
    for (int i = 0; i < MaxBuffers; ++i) {
        if (aBuffer.Ptr() == (const TUint8*)pcmBuf_[i]) { idx = i; break; }
    }
    // Ignore completions for buffers we already own again (stale aborts from a
    // previous Stop()).
    if (idx < 0 || isFreeBuf(idx)) return;

    // This block has been played: publish its position, then recycle it.
    curElapsedFrames_ = bufEndElapsed_[idx];
    curToken_ = bufToken_[idx];
    returnFreeBuf(idx);
    pumpQueue();
}

void SymbianStreamOutput::MaoscPlayComplete(TInt aError) {
    playing_ = false;
    opening_ = false;
    if (aError == KErrUnderflow) {
        ++underruns_;
        Log::warn(QLatin1String("SymbianStreamOutput: KErrUnderflow, restarting stream"));
        start();
    } else if (aError == KErrInUse || aError == KErrDied || aError == KErrAccessDenied) {
        Log::warn(QString::fromLatin1("SymbianStreamOutput interrupted (%1)").arg(aError));
        emit interrupted();
    }
}
#endif

} // namespace cr
