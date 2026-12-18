#include "audio/DecodeWorker.h"
#include "audio/DecoderFactory.h"
#include "core/Log.h"
#include "core/Settings.h"
#include <QFileInfo>
#include <string.h>

namespace cr {

enum { kDecodeChunkFrames = 1024 };

// Spec section 5: sources that already carry plenty of dynamic information get
// no extra DRE (it mostly adds gain pumping). The decision is made once, when
// the track is opened, so the level can never step mid-playback. VBR uses the
// header-declared nominal bitrate, never an instantaneous value.
static int effectiveDreLevel(const AudioFormat &f) {
    int lvl = Settings::instance().dreLevel;
    if (lvl <= 0) return 0;
    if (f.codecName.compare(QLatin1String("FLAC"), Qt::CaseInsensitive) == 0) return 0;
    if (f.isVbr) {
        if (f.bitrateKbps >= 240) return 0;
    } else if (f.bitrateKbps >= 256) {
        return 0;
    }
    return lvl;
}

DecodeWorker::DecodeWorker(PcmRing *ring, DspChain *dsp, QObject *parent)
    : QObject(parent),
      ring_(ring),
      dsp_(dsp),
      decoder_(0),
      cueStartFrame_(0),
      cueEndFrame_(-1),
      srcBaseFrame_(0),
      srcSampleRate_(44100),
      pendingOutFrames_(0),
      pendingOutOff_(0),
      pendingCmd_(CmdNone),
      pendingSeekMs_(0),
      hasNextSpec_(false),
      paused_(false),
      durationMs_(-1),
      basePosMs_(0),
      activeToken_(0),
      fmtSampleRate_(44100),
      fmtChannels_(2),
      fmtBits_(16),
      fmtBitrate_(0),
      fmtIsVbr_(0),
      eofReached_(0),
      errorSeq_(0),
      startedSeq_(0),
      startedToken_(0),
      dspDirty_(0),
      started_(false) {
    pcm24_.resize(kDecodeChunkFrames * 2);
    resamp24_.resize(kDecodeChunkFrames * 4);
    pendingOut_.resize(kDecodeChunkFrames * 4);
}

DecodeWorker::~DecodeWorker() {
    stopWorker();
}

void DecodeWorker::startWorker() {
    if (started_) return;
    started_ = true;
    Log::info(QLatin1String("DecodeWorker: pump armed (GUI-thread decode)"));
}

void DecodeWorker::stopWorker() {
    started_ = false;
    {
        QMutexLocker lk(&cmdMutex_);
        pendingCmd_ = CmdNone;
        hasNextSpec_ = false;
    }
    closeCurrentDecoder();
    if (ring_) ring_->setEof(false);
    pendingOutFrames_ = 0;
    pendingOutOff_ = 0;
    activeToken_ = 0;
    eofReached_ = 0;
}

void DecodeWorker::postOpen(const WorkerTrackSpec &spec, qint64 seekMs) {
    QMutexLocker lk(&cmdMutex_);
    pendingCmd_ = CmdOpen;
    pendingSpec_ = spec;
    pendingSeekMs_ = seekMs;
    hasNextSpec_ = false;
    paused_ = false;
}

void DecodeWorker::postSetNext(const WorkerTrackSpec &spec) {
    QMutexLocker lk(&cmdMutex_);
    nextSpec_ = spec;
    hasNextSpec_ = true;
}

void DecodeWorker::postClearNext() {
    QMutexLocker lk(&cmdMutex_);
    hasNextSpec_ = false;
}

void DecodeWorker::postSeek(qint64 ms) {
    QMutexLocker lk(&cmdMutex_);
    if (pendingCmd_ == CmdNone || pendingCmd_ == CmdSeek) {
        pendingCmd_ = CmdSeek;
        pendingSeekMs_ = ms;
    }
}

void DecodeWorker::postPause(bool paused) {
    QMutexLocker lk(&cmdMutex_);
    paused_ = paused;
}

void DecodeWorker::postCloseTrack() {
    QMutexLocker lk(&cmdMutex_);
    pendingCmd_ = CmdClose;
    hasNextSpec_ = false;
}

void DecodeWorker::notifyDspUpdated() {
    dspDirty_ = 1;
}

qint64 DecodeWorker::currentDurationMs() const {
    QMutexLocker lk(&infoMutex_);
    return durationMs_;
}

QString DecodeWorker::codecName() const {
    QMutexLocker lk(&infoMutex_);
    return codecStr_;
}

qint64 DecodeWorker::baseFrameOffsetMs() const {
    QMutexLocker lk(&infoMutex_);
    return basePosMs_;
}

QString DecodeWorker::lastError() const {
    QMutexLocker lk(&infoMutex_);
    return lastErrStr_;
}

void DecodeWorker::closeCurrentDecoder() {
    if (decoder_) {
        decoder_->close();
        delete decoder_;
        decoder_ = 0;
    }
}

void DecodeWorker::setInfoFromFormat(const AudioFormat &f, const WorkerTrackSpec &spec) {
    QMutexLocker lk(&infoMutex_);
    codecStr_ = f.codecName;
    if (spec.cueEndMs > spec.cueStartMs) {
        durationMs_ = spec.cueEndMs - spec.cueStartMs;
    } else if (f.totalFrames >= 0 && f.sampleRate > 0) {
        durationMs_ = f.totalFrames * 1000LL / (qint64)f.sampleRate;
    } else {
        durationMs_ = -1;
    }
    fmtSampleRate_ = f.sampleRate;
    fmtChannels_ = f.channels;
    fmtBits_ = f.bitsPerSample;
    fmtBitrate_ = f.bitrateKbps;
    fmtIsVbr_ = f.isVbr ? 1 : 0;
}

bool DecodeWorker::openDecoderForSpec(const WorkerTrackSpec &spec, qint64 seekMs, bool resetDsp) {
    closeCurrentDecoder();
    AudioDecoder *dec = DecoderFactory::createForFile(spec.path);
    QString err;
    if (!dec) {
        err = QString::fromUtf8("不支持的音频格式");
    } else if (!dec->open(spec.path, &err)) {
        delete dec;
        dec = 0;
    }

    if (!dec) {
        QMutexLocker lk(&infoMutex_);
        lastErrStr_ = err.isEmpty() ? QString::fromUtf8("无法解码文件") : err;
        eofReached_ = 1;
        ring_->setEof(true);
        errorSeq_.fetchAndAddOrdered(1);
        Log::warn(QString::fromLatin1("DecodeWorker open failed (%1): %2").arg(spec.path, lastErrStr_));
        return false;
    }

    decoder_ = dec;
    curSpec_ = spec;
    const AudioFormat &f = decoder_->format();
    srcSampleRate_ = f.sampleRate > 0 ? f.sampleRate : 44100;
    cueStartFrame_ = (spec.cueStartMs > 0) ? (spec.cueStartMs * srcSampleRate_ / 1000LL) : 0;
    cueEndFrame_ = (spec.cueEndMs > spec.cueStartMs) ? (spec.cueEndMs * srcSampleRate_ / 1000LL) : -1;

    qint64 startRelMs = qMax((qint64)0, seekMs);
    qint64 targetSrcFrame = cueStartFrame_ + (startRelMs * srcSampleRate_ / 1000LL);
    if (targetSrcFrame > 0) {
        decoder_->seekToFrame(targetSrcFrame);
    }
    srcBaseFrame_ = targetSrcFrame;

    resampler_.configure(srcSampleRate_, 44100, 4);
    if (resetDsp) {
        resampler_.reset();
        dsp_->setSampleRate(44100);
        dsp_->reset();
    }

    ReplayGainInfo rg = spec.hasCustomRg ? spec.replayGain : decoder_->replayGain();
    dsp_->syncFromSettings();
    dsp_->applyMoodEqForPath(spec.path);
    dsp_->dre().setLevel(effectiveDreLevel(f));
    dsp_->setReplayGain(Settings::instance().replayGain, rg);

    setInfoFromFormat(f, spec);
    Log::info(QString::fromLatin1("DecodeWorker: opened %1 codec=%2 sr=%3 ch=%4")
                  .arg(QFileInfo(spec.path).fileName()).arg(f.codecName).arg(f.sampleRate).arg(f.channels));
    {
        QMutexLocker lk(&infoMutex_);
        basePosMs_ = startRelMs;
    }

    PcmRing::TrackMarker m;
    m.token = spec.token;
    m.startFrameInSrc = targetSrcFrame;
    m.srcSampleRate = srcSampleRate_;
    ring_->pushMarker(m);

    activeToken_ = spec.token;
    startedToken_ = spec.token;
    startedSeq_.fetchAndAddOrdered(1);
    eofReached_ = 0;
    ring_->setEof(false);
    return true;
}

// Push staged PCM into the ring. Returns false when the ring is still full,
// in which case the remainder is kept for the next step().
bool DecodeWorker::flushPendingOut() {
    if (pendingOutOff_ >= pendingOutFrames_) return true;
    int w = ring_->write(pendingOut_.constData() + pendingOutOff_ * 2,
                         pendingOutFrames_ - pendingOutOff_);
    if (w > 0) pendingOutOff_ += w;
    return pendingOutOff_ >= pendingOutFrames_;
}

bool DecodeWorker::hasPendingCommand() const {
    QMutexLocker lk(&cmdMutex_);
    return pendingCmd_ != CmdNone;
}

void DecodeWorker::applyPendingCommands() {
    // Bounded: at most a few commands can be queued at once, and each step()
    // consumes exactly one.
    for (int i = 0; i < 8 && hasPendingCommand(); ++i) step();
}

DecodeWorker::CmdType DecodeWorker::takePendingCmd(WorkerTrackSpec *spec, qint64 *seekMs) {
    QMutexLocker lk(&cmdMutex_);
    CmdType cmd = pendingCmd_;
    if (cmd != CmdNone) {
        if (spec) *spec = pendingSpec_;
        if (seekMs) *seekMs = pendingSeekMs_;
        pendingCmd_ = CmdNone;
    }
    return cmd;
}

bool DecodeWorker::step() {
    WorkerTrackSpec spec;
    qint64 seekMs = 0;
    CmdType cmd = takePendingCmd(&spec, &seekMs);

    if (cmd == CmdQuit) {
        closeCurrentDecoder();
        return false;
    }
    if (cmd == CmdClose) {
        closeCurrentDecoder();
        ring_->clear();
        pendingOutFrames_ = 0;
        pendingOutOff_ = 0;
        activeToken_ = 0;
        eofReached_ = 0;
        return true;
    }
    if (cmd == CmdOpen) {
        ring_->clear();
        pendingOutFrames_ = 0;
        pendingOutOff_ = 0;
        openDecoderForSpec(spec, seekMs, true);
        return true;
    }
    if (cmd == CmdSeek) {
        if (decoder_) {
            qint64 sMs = qMax((qint64)0, seekMs);
            qint64 tgt = cueStartFrame_ + (sMs * srcSampleRate_ / 1000LL);
            if (decoder_->seekToFrame(tgt)) {
                ring_->clear();
                pendingOutFrames_ = 0;
                pendingOutOff_ = 0;
                resampler_.reset();
                dsp_->reset();
                {
                    QMutexLocker lk(&infoMutex_);
                    basePosMs_ = sMs;
                }
                PcmRing::TrackMarker m;
                m.token = curSpec_.token;
                m.startFrameInSrc = tgt;
                m.srcSampleRate = srcSampleRate_;
                ring_->pushMarker(m);
                eofReached_ = 0;
                ring_->setEof(false);
            }
        }
        return true;
    }

    bool isPaused = false;
    {
        QMutexLocker lk(&cmdMutex_);
        isPaused = paused_;
    }
    if (!decoder_ || isPaused || eofReached_ != 0) return false;

    if (dspDirty_ != 0) {
        dspDirty_ = 0;
        dsp_->syncFromSettings();
        dsp_->applyMoodEqForPath(curSpec_.path);
        dsp_->dre().setLevel(effectiveDreLevel(decoder_->format()));
        ReplayGainInfo rg = curSpec_.hasCustomRg ? curSpec_.replayGain : decoder_->replayGain();
        dsp_->setReplayGain(Settings::instance().replayGain, rg);
    }

    // Any PCM left over from a partially written chunk goes first.
    if (!flushPendingOut()) return false;

    // Keep the ring topped up: write a chunk only when there is room for the
    // worst case resampled output (8 kHz -> 44.1 kHz is ~5.6x, chunk is 1024).
    if (ring_->availableWrite() < kDecodeChunkFrames * 3) return false;

    int want = kDecodeChunkFrames;
    if (cueEndFrame_ >= 0) {
        qint64 rem = cueEndFrame_ - decoder_->framePosition();
        if (rem <= 0) want = 0;
        else if (rem < want) want = (int)rem;
    }

    if (pcm24_.size() < kDecodeChunkFrames * 2) pcm24_.resize(kDecodeChunkFrames * 2);
    int got = (want > 0) ? decoder_->read(pcm24_.data(), want) : 0;
    if (got <= 0) {
        // Seamless (gapless) transition to the preloaded next track.
        WorkerTrackSpec nextCopy;
        bool switched = false;
        if (Settings::instance().gapless) {
            QMutexLocker lk(&cmdMutex_);
            if (hasNextSpec_) {
                nextCopy = nextSpec_;
                hasNextSpec_ = false;
                switched = true;
            }
        }
        if (switched) {
            openDecoderForSpec(nextCopy, 0, false);
            return true;
        }
        eofReached_ = 1;
        ring_->setEof(true);
        return true;
    }

    int outFrames = 0;
    qint32 *procBuf = pcm24_.data();
    if (resampler_.isBypass()) {
        outFrames = got;
    } else {
        int cap = (got * 44100) / qMax(8000, srcSampleRate_) + 64;
        if (resamp24_.size() < cap * 2) resamp24_.resize(cap * 2);
        outFrames = resampler_.process(pcm24_.constData(), got, resamp24_.data(), cap);
        procBuf = resamp24_.data();
    }
    if (outFrames <= 0) return true;

    if (pendingOut_.size() < outFrames * 2) pendingOut_.resize(outFrames * 2);
    dsp_->processToInt16(procBuf, outFrames, pendingOut_.data());
    pendingOutFrames_ = outFrames;
    pendingOutOff_ = 0;
    flushPendingOut();
    return true;
}

} // namespace cr
