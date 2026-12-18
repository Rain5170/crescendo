#include "audio/AudioEngine.h"
#include "audio/DecoderFactory.h"
#include "audio/NullSink.h"
#include "audio/SymbianStreamOutput.h"
#include "audio/DesktopAudioSink.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/Session.h"
#include "core/Settings.h"
#include "dsp/Fft.h"
#include "platform/VolumeController.h"

#include <QFileInfo>
#include <stdlib.h>

namespace cr {

static bool g_audioStarved = false;

bool AudioEngine::audioStarved() { return g_audioStarved; }

AudioEngine::AudioEngine(bool useNullSink, bool fastNullSink, QObject *parent)
    : QObject(parent),
      dsp_(),
      worker_(&ring_, &dsp_),
      swSink_(0),
      hwPlayer_(0),
      useNullSink_(useNullSink),
      fastNullSink_(fastNullSink),
      hwPath_(false),
      shufflePos_(0),
      queueIndex_(-1),
      state_(Stopped),
      mode_((PlaybackMode)qBound(0, Settings::instance().playbackMode, 3)),
      nextToken_(1),
      activeToken_(0),
      lastPolledErrorSeq_(0),
      lastPolledStartSeq_(0),
      consecutiveErrors_(0),
      nextPreloaded_(false),
      preloadedQueueIdx_(-1),
      preloadedToken_(0),
      pausedByCall_(false),
      lastReportedPosMs_(0),
      hwCachedPosMs_(0),
      hwCachedDurMs_(-1),
      sleepRemainingMs_(0),
      sleepAfterTrack_(false),
      sessionSaveAccumMs_(0),
      uiActive_(true),
      pollTimer_(0),
      decodeTimer_(0),
      pumpIdle_(0),
      buffering_(false),
      swWatchFrames_(0),
      swWatchActive_(false),
      forceHw_(false) {
    dsp_.syncFromSettings();
    // NOTE: the decode pump is deliberately not armed here. Nothing that can
    // fail belongs in the app-startup path.

    pollTimer_ = new QTimer(this);
    pollTimer_->setInterval(150);
    connect(pollTimer_, SIGNAL(timeout()), this, SLOT(onPollTick()));

    // Software decode is pumped from the GUI thread (see DecodeWorker.h).
    // Two timers: an adaptive periodic timer that sleeps 75 ms once the ring is
    // well buffered (~1.2s) and wakes at 10-25 ms when draining, plus a 0 ms
    // recovery pump active only during severe low-buffer (<450 ms) states.
    decodeTimer_ = new QTimer(this);
    decodeTimer_->setInterval(10);
    connect(decodeTimer_, SIGNAL(timeout()), this, SLOT(onDecodeTick()));

    pumpIdle_ = new QTimer(this);
    pumpIdle_->setInterval(0);
    pumpIdle_->setSingleShot(false);
    connect(pumpIdle_, SIGNAL(timeout()), this, SLOT(onPumpIdle()));

    updateTimerRates();
}

int AudioEngine::bufferedMs() const {
    return (int)((qint64)ring_.availableRead() * 1000LL / 44100LL);
}

// Decode until the budget runs out or the decoder has nothing to give.
// Returns the number of steps taken.
int AudioEngine::pumpOnce(int budgetMs, int maxSteps) {
    int steps = 0;
    QTime t;
    t.start();
    for (int i = 0; i < maxSteps; ++i) {
        if (!worker_.step()) break;
        ++steps;
        if (t.elapsed() >= budgetMs) break;
    }
    return steps;
}

void AudioEngine::onDecodeTick() {
    if (hwPath_ || state_ != Playing || !worker_.isRunning() || worker_.isEofReached()) {
        if (pumpIdle_ && pumpIdle_->isActive()) pumpIdle_->stop();
        return;
    }
    int fill = bufferedMs();
    int steps = 0;
    if (fill < 1400) {
        int budget = (fill < 200) ? 30 : (fill < 450 ? 20 : (fill < 800 ? 12 : 6));
        steps = pumpOnce(budget, 48);
    }

    // Only re-read the ring (one lock + 64-bit divide) when something was
    // actually decoded; otherwise the fill level is unchanged by definition.
    int afterFill = (steps > 0) ? bufferedMs() : fill;
    int nextMs = (afterFill >= 1150) ? 75 : (afterFill >= 700 ? 25 : 10);
    if (decodeTimer_->interval() != nextMs) decodeTimer_->setInterval(nextMs);

    if (afterFill < 450 && !useNullSink_) {
        if (!pumpIdle_->isActive()) pumpIdle_->start();
    } else if (pumpIdle_->isActive()) {
        pumpIdle_->stop();
    }
}

void AudioEngine::onPumpIdle() {
    if (hwPath_ || state_ != Playing || !worker_.isRunning() || useNullSink_ ||
        worker_.isEofReached()) {
        pumpIdle_->stop();
        return;
    }
    if (bufferedMs() >= 900) {
        pumpIdle_->stop();
        return;
    }
    if (pumpOnce(6, 8) == 0) pumpIdle_->stop();
}

void AudioEngine::updateBufferingState() {
    if (hwPath_ || state_ != Playing) {
        // Nothing to measure on the HW path (ring unused) or while idle; skip
        // the ring lock entirely.
        g_audioStarved = false;
        if (buffering_) {
            buffering_ = false;
            emit bufferingChanged(false);
        }
        return;
    }
    int fill = bufferedMs();
    // Publish the starvation flag for UI consumers (spec section 1).
    g_audioStarved = (fill < 420);
    // Do not flag "buffering" right after a seek: the buffer is empty by
    // design for a moment while the stream re-opens.
    if (lastSeekAt_.isValid() && lastSeekAt_.elapsed() < 1200) return;
    if (!buffering_ && fill < 40) {
        buffering_ = true;
        emit bufferingChanged(true);
    } else if (buffering_ && fill > 600) {
        buffering_ = false;
        emit bufferingChanged(false);
    }
}

void AudioEngine::setUiActive(bool active) {
    if (uiActive_ == active) return;
    uiActive_ = active;
    updateTimerRates();
}

// Keeps wakeup cost proportional to what the engine is doing:
// Stopped/Paused -> 0 Hz pollTimer_ (deep sleep), Playing SW/HW -> 150ms UI active / 600ms backgrounded.
void AudioEngine::updateTimerRates() {
    bool playing = (state_ == Playing);
    bool decoding = playing && !hwPath_;
    if (pollTimer_) {
        if (playing) {
            int pInt = uiActive_ ? 150 : 600;
            if (pollTimer_->interval() != pInt) pollTimer_->setInterval(pInt);
            if (!pollTimer_->isActive()) {
                pollClock_.start();
                pollTimer_->start(pInt);
            }
        } else if (pollTimer_->isActive()) {
            pollTimer_->stop();
        }
    }
    if (decodeTimer_) {
        if (decoding) {
            if (!decodeTimer_->isActive()) decodeTimer_->start(10);
        } else if (decodeTimer_->isActive()) {
            decodeTimer_->stop();
        }
    }
    if (!decoding && pumpIdle_ && pumpIdle_->isActive()) pumpIdle_->stop();
}


AudioEngine::~AudioEngine() {
    saveSessionNow();
    pollTimer_->stop();
    closeAllBackends();
    worker_.stopWorker();
}

void AudioEngine::closeAllBackends() {
    if (swSink_) {
        swSink_->close();
        delete swSink_;
        swSink_ = 0;
    }
    if (hwPlayer_) {
        hwPlayer_->close();
        delete hwPlayer_;
        hwPlayer_ = 0;
    }
}

void AudioEngine::ensureSwSinkOpen() {
    if (swSink_) return;
    if (useNullSink_) {
        swSink_ = new NullSink(!fastNullSink_, this);
    } else {
#ifdef __SYMBIAN32__
        swSink_ = new SymbianStreamOutput(this);
#else
        swSink_ = new DesktopAudioSink(this);
#endif
    }
    connect(swSink_, SIGNAL(interrupted()), this, SLOT(onSinkInterrupted()));
    QString err;
    if (!swSink_->open(&ring_, &err)) {
        Log::error(QString::fromLatin1("AudioEngine: SW sink open failed: %1").arg(err));
        emit errorMessage(err);
    } else {
        Log::info(QLatin1String("AudioEngine: SW sink opened"));
    }
}

void AudioEngine::setQueue(const QVector<QueueTrack> &tracks, int startIndex, bool autoPlay) {
    queue_ = tracks;
    if (queue_.isEmpty()) {
        clearQueue();
        return;
    }
    if (startIndex < 0 || startIndex >= queue_.size()) startIndex = 0;
    queueIndex_ = startIndex;
    rebuildShuffleOrder();
    consecutiveErrors_ = 0;
    playIndex(queueIndex_, 0, autoPlay);
}

void AudioEngine::insertNext(const QueueTrack &track) {
    if (queue_.isEmpty()) {
        QVector<QueueTrack> q;
        q.append(track);
        setQueue(q, 0, true);
        return;
    }
    int ins = qBound(0, queueIndex_ + 1, queue_.size());
    queue_.insert(ins, track);
    rebuildShuffleOrder();
    nextPreloaded_ = false;
    scheduleNextForGapless();
}

void AudioEngine::enqueue(const QueueTrack &track) {
    bool wasEmpty = queue_.isEmpty();
    queue_.append(track);
    if (wasEmpty) {
        setQueue(queue_, 0, true);
        return;
    }
    rebuildShuffleOrder();
    scheduleNextForGapless();
}

void AudioEngine::removeFromQueue(int index) {
    if (index < 0 || index >= queue_.size()) return;
    bool removingCurrent = (index == queueIndex_);
    queue_.remove(index);
    if (queue_.isEmpty()) {
        clearQueue();
        return;
    }
    if (index < queueIndex_) {
        --queueIndex_;
    } else if (removingCurrent) {
        if (queueIndex_ >= queue_.size()) queueIndex_ = 0;
        playIndex(queueIndex_, 0, state_ == Playing);
        return;
    }
    rebuildShuffleOrder();
    nextPreloaded_ = false;
    scheduleNextForGapless();
}

void AudioEngine::moveInQueue(int fromIndex, int toIndex) {
    if (fromIndex < 0 || fromIndex >= queue_.size() ||
        toIndex < 0 || toIndex >= queue_.size() || fromIndex == toIndex) return;
    QueueTrack item = queue_[fromIndex];
    queue_.remove(fromIndex);
    queue_.insert(toIndex, item);
    if (queueIndex_ == fromIndex) {
        queueIndex_ = toIndex;
    } else if (fromIndex < queueIndex_ && toIndex >= queueIndex_) {
        --queueIndex_;
    } else if (fromIndex > queueIndex_ && toIndex <= queueIndex_) {
        ++queueIndex_;
    }
    rebuildShuffleOrder();
    nextPreloaded_ = false;
    scheduleNextForGapless();
}

void AudioEngine::clearQueue() {
    stop();
    queue_.clear();
    shuffleOrder_.clear();
    queueIndex_ = -1;
    emit trackChanged(-1);
}

QueueTrack AudioEngine::currentTrack() const {
    if (queueIndex_ >= 0 && queueIndex_ < queue_.size()) return queue_[queueIndex_];
    return QueueTrack();
}

void AudioEngine::rebuildShuffleOrder() {
    shuffleOrder_.clear();
    int n = queue_.size();
    if (n <= 0) return;
    for (int i = 0; i < n; ++i) shuffleOrder_.append(i);
    for (int i = n - 1; i > 0; --i) {
        int j = qrand() % (i + 1);
        int tmp = shuffleOrder_[i];
        shuffleOrder_[i] = shuffleOrder_[j];
        shuffleOrder_[j] = tmp;
    }
    if (queueIndex_ >= 0 && queueIndex_ < n) {
        int pos = shuffleOrder_.indexOf(queueIndex_);
        if (pos > 0) {
            int tmp = shuffleOrder_[0];
            shuffleOrder_[0] = shuffleOrder_[pos];
            shuffleOrder_[pos] = tmp;
        }
        shufflePos_ = 0;
    }
}

static bool shouldUseHardwarePath(const QString &path) {
    QString ext = QFileInfo(path).suffix().toLower();
    if (!DecoderFactory::isSoftwareSupported(ext)) return true;
    if (ext == QLatin1String("mp3") && Settings::instance().hwMp3Decode) {
#ifdef __SYMBIAN32__
        return true;
#endif
    }
    return false;
}

bool AudioEngine::playIndex(int index, qint64 seekMs, bool autoPlay) {
    if (index < 0 || index >= queue_.size()) return false;
    queueIndex_ = index;
    if (mode_ == Shuffle && !shuffleOrder_.isEmpty()) {
        int p = shuffleOrder_.indexOf(index);
        if (p >= 0) shufflePos_ = p;
    }
    return openTrackInternal(index, seekMs, autoPlay);
}

bool AudioEngine::openTrackInternal(int index, qint64 seekMs, bool autoPlay) {
    const QueueTrack &qt = queue_[index];
    nextPreloaded_ = false;
    preloadedQueueIdx_ = -1;
    preloadedToken_ = 0;
    lastReportedPosMs_ = seekMs;
    hwCachedPosMs_ = seekMs;
    hwCachedDurMs_ = -1;

    bool useHw = forceHw_ || shouldUseHardwarePath(qt.path);
    forceHw_ = false;
    Log::info((useHw ? QString::fromLatin1("AudioEngine: HW path ") : QString::fromLatin1("AudioEngine: SW path "))
              + QFileInfo(qt.path).fileName());
    if (useHw) {
        hwPath_ = true;
        worker_.postCloseTrack();
        if (swSink_) { swSink_->close(); delete swSink_; swSink_ = 0; }
        if (!hwPlayer_) {
            hwPlayer_ = new SymbianMmfPlayer(this);
            connect(hwPlayer_, SIGNAL(initialized(qint64)), this, SLOT(onHwInitialized(qint64)));
            connect(hwPlayer_, SIGNAL(finished()), this, SLOT(onHwFinished()));
            connect(hwPlayer_, SIGNAL(interrupted()), this, SLOT(onSinkInterrupted()));
            connect(hwPlayer_, SIGNAL(errorOccurred(QString)), this, SLOT(onHwError(QString)));
        }
        QString err;
        if (!hwPlayer_->open(qt.path, &err)) {
            ++consecutiveErrors_;
            emit errorMessage(QString::fromUtf8("无法播放：") + QFileInfo(qt.path).fileName() + QLatin1String(" (") + err + QLatin1String(")"));
            if (consecutiveErrors_ < 5 && consecutiveErrors_ < queue_.size()) {
                next(false);
            } else {
                stop();
            }
            return false;
        }
        if (seekMs > 0) hwPlayer_->seekToMs(seekMs);
        if (autoPlay) {
            hwPlayer_->play();
            state_ = Playing;
        } else {
            state_ = Paused;
        }
        consecutiveErrors_ = 0;
        updateTimerRates();
        emit trackChanged(queueIndex_);
        emit stateChanged((int)state_);
        return true;
    }

    // Software path (WAV / FLAC / MP3)
    hwPath_ = false;
    if (hwPlayer_) { hwPlayer_->close(); delete hwPlayer_; hwPlayer_ = 0; }
    ensureSwSinkOpen();

    int tok = nextToken_++;
    activeToken_ = tok;
    WorkerTrackSpec spec;
    spec.path = qt.path;
    spec.token = tok;
    spec.cueStartMs = qt.cueStartMs;
    spec.cueEndMs = qt.cueEndMs;
    spec.replayGain = qt.replayGain;
    spec.hasCustomRg = qt.hasCustomRg;

    worker_.startWorker();
    worker_.postOpen(spec, seekMs);
    swWatchFrames_ = ring_.totalWrittenFrames();
    swWatchStart_.start();
    swWatchActive_ = true;
    if (autoPlay) {
        worker_.postPause(false);
        if (swSink_) swSink_->start();
        state_ = Playing;
    } else {
        worker_.postPause(true);
        if (swSink_) swSink_->pause();
        state_ = Paused;
    }

    scheduleNextForGapless();
    updateTimerRates();
    emit trackChanged(queueIndex_);
    emit stateChanged((int)state_);
    return true;
}

void AudioEngine::scheduleNextForGapless() {
    if (hwPath_ || !Settings::instance().gapless || queue_.isEmpty()) return;
    int nxt = computeNextIndex(false);
    if (nxt < 0 || nxt >= queue_.size()) {
        worker_.postClearNext();
        nextPreloaded_ = false;
        return;
    }
    const QueueTrack &nt = queue_[nxt];
    if (shouldUseHardwarePath(nt.path)) {
        worker_.postClearNext();
        nextPreloaded_ = false;
        return;
    }
    WorkerTrackSpec spec;
    spec.path = nt.path;
    spec.token = nextToken_++;
    spec.cueStartMs = nt.cueStartMs;
    spec.cueEndMs = nt.cueEndMs;
    spec.replayGain = nt.replayGain;
    spec.hasCustomRg = nt.hasCustomRg;
    preloadedQueueIdx_ = nxt;
    preloadedToken_ = spec.token;
    nextPreloaded_ = true;
    worker_.postSetNext(spec);
}

void AudioEngine::play() {
    if (queue_.isEmpty()) return;
    if (state_ == Stopped) {
        playIndex(queueIndex_ >= 0 ? queueIndex_ : 0, 0, true);
        return;
    }
    if (hwPath_) {
        if (hwPlayer_) hwPlayer_->play();
    } else {
        worker_.postPause(false);
        if (swSink_) swSink_->resume();
    }
    state_ = Playing;
    updateTimerRates();
    emit stateChanged((int)state_);
}

void AudioEngine::pause() {
    if (state_ != Playing) return;
    if (hwPath_) {
        if (hwPlayer_) hwPlayer_->pause();
    } else {
        if (swSink_) swSink_->pause();
        worker_.postPause(true);
    }
    state_ = Paused;
    updateTimerRates();
    emit stateChanged((int)state_);
    saveSessionNow();
}

void AudioEngine::togglePlayPause() {
    if (state_ == Playing) pause();
    else                   play();
}

void AudioEngine::stop() {
    VolumeController::instance().setFadeQ15(32768);
    if (hwPlayer_) hwPlayer_->stop();
    if (swSink_) swSink_->pause();
    worker_.postCloseTrack();
    state_ = Stopped;
    lastReportedPosMs_ = 0;
    updateTimerRates();
    emit stateChanged((int)state_);
    saveSessionNow();
}

int AudioEngine::computeNextIndex(bool wrapForSequential) {
    int n = queue_.size();
    if (n <= 0) return -1;
    if (mode_ == SingleLoop) return queueIndex_;
    if (mode_ == Shuffle) {
        if (shuffleOrder_.size() != n) rebuildShuffleOrder();
        int nextPos = shufflePos_ + 1;
        if (nextPos >= shuffleOrder_.size()) {
            rebuildShuffleOrder();
            nextPos = 0;
        }
        return shuffleOrder_[nextPos];
    }
    if (queueIndex_ + 1 < n) return queueIndex_ + 1;
    if (mode_ == ListLoop || wrapForSequential) return 0;
    return -1;
}

int AudioEngine::computePrevIndex() {
    int n = queue_.size();
    if (n <= 0) return -1;
    if (mode_ == Shuffle && !shuffleOrder_.isEmpty()) {
        int p = (shufflePos_ - 1 + shuffleOrder_.size()) % shuffleOrder_.size();
        return shuffleOrder_[p];
    }
    return (queueIndex_ - 1 + n) % n;
}

void AudioEngine::next(bool userInitiated) {
    if (queue_.isEmpty()) return;
    if (userInitiated) consecutiveErrors_ = 0;
    int nxt = computeNextIndex(userInitiated);
    if (nxt < 0) {
        stop();
        return;
    }
    if (mode_ == Shuffle && !shuffleOrder_.isEmpty()) {
        int p = shuffleOrder_.indexOf(nxt);
        if (p >= 0) shufflePos_ = p;
    }
    playIndex(nxt, 0, true);
}

void AudioEngine::prev() {
    if (queue_.isEmpty()) return;
    if (positionMs() >= 3000) {
        seekToMs(0);
        return;
    }
    consecutiveErrors_ = 0;
    int prv = computePrevIndex();
    if (prv >= 0) playIndex(prv, 0, true);
}

bool AudioEngine::seekToMs(qint64 ms) {
    if (queue_.isEmpty()) return false;
    if (ms < 0) ms = 0;
    if (hwPath_) {
        if (hwPlayer_) {
            hwCachedPosMs_ = ms;
            return hwPlayer_->seekToMs(ms);
        }
        return false;
    }
    worker_.postSeek(ms);
    // Apply the seek synchronously and drop whatever is still queued in the
    // audio device, otherwise the tail of the old position keeps playing for
    // up to half a second after the user scrubbed.
    worker_.applyPendingCommands();
    if (swSink_ && state_ == Playing) {
        swSink_->pause();
        swSink_->resetPosition();
        swSink_->resume();
    }
    lastSeekAt_.start();
    lastReportedPosMs_ = ms;
    emit positionChanged(ms);
    return true;
}

void AudioEngine::setPlaybackMode(PlaybackMode m) {
    mode_ = m;
    Settings::instance().playbackMode = (int)m;
    Settings::instance().saveSoon(800);
    if (mode_ == Shuffle) rebuildShuffleOrder();
    nextPreloaded_ = false;
    scheduleNextForGapless();
}

void AudioEngine::setSleepTimer(int minutes) {
    VolumeController::instance().setFadeQ15(32768);
    if (minutes < 0) {
        sleepAfterTrack_ = true;
        sleepRemainingMs_ = 0;
    } else if (minutes == 0) {
        sleepAfterTrack_ = false;
        sleepRemainingMs_ = 0;
    } else {
        sleepAfterTrack_ = false;
        sleepRemainingMs_ = minutes * 60 * 1000;
    }
    emit sleepChanged(sleepRemainingSeconds(), sleepAfterTrack_);
}

int AudioEngine::sleepRemainingSeconds() const {
    return (sleepRemainingMs_ + 999) / 1000;
}

void AudioEngine::updateSleepTimer(int elapsedMs) {
    if (sleepRemainingMs_ <= 0) return;
    sleepRemainingMs_ -= elapsedMs;
    if (sleepRemainingMs_ <= 0) {
        sleepRemainingMs_ = 0;
        VolumeController::instance().setFadeQ15(32768);
        pause();
        emit sleepChanged(0, false);
        return;
    }
    if (sleepRemainingMs_ < 5000) {
        int fade = (sleepRemainingMs_ * 32768) / 5000;
        VolumeController::instance().setFadeQ15(fade);
    }
    emit sleepChanged(sleepRemainingSeconds(), false);
}

qint64 AudioEngine::positionMs() const {
    if (hwPath_) {
        return hwPlayer_ ? hwPlayer_->positionMs() : hwCachedPosMs_;
    }
    if (swSink_ && swSink_->currentToken() == activeToken_) {
        qint64 base = worker_.baseFrameOffsetMs();
        qint64 elMs = swSink_->currentElapsedFrames() * 1000LL / 44100LL;
        return base + elMs;
    }
    return lastReportedPosMs_;
}

qint64 AudioEngine::durationMs() const {
    if (hwPath_) return hwCachedDurMs_;
    return worker_.currentDurationMs();
}

int AudioEngine::sampleRate() const   { return hwPath_ ? 44100 : worker_.sampleRate(); }
int AudioEngine::channels() const     { return hwPath_ ? 2 : worker_.channels(); }
int AudioEngine::bitsPerSample() const{ return hwPath_ ? 16 : worker_.bitsPerSample(); }
int AudioEngine::bitrateKbps() const  { return hwPath_ ? 0 : worker_.bitrateKbps(); }
bool AudioEngine::isVbr() const       { return hwPath_ ? false : worker_.isVbr(); }
QString AudioEngine::codecName() const{ return hwPath_ ? QFileInfo(currentTrack().path).suffix().toUpper() : worker_.codecName(); }
int AudioEngine::underrunCount() const{ return swSink_ ? swSink_->underrunCount() : 0; }

void AudioEngine::notifyDspChanged() {
    dsp_.setMasterEnabled(Settings::instance().dspMaster);
    worker_.notifyDspUpdated();
}

bool AudioEngine::copyLevels(int *left, int *right) {
    if (left) *left = 0;
    if (right) *right = 0;
    if (hwPath_ || state_ != Playing) return false;
    ring_.takeRecentPeaks(left, right);
    return true;
}

bool AudioEngine::copySpectrumBands(quint8 *out32) {
    if (!out32 || hwPath_ || state_ != Playing) return false;
    qint16 snap[PcmRing::SpectrumFrames * 2];
    int n = ring_.copySpectrumSnapshot(snap);
    if (n < 64) return false;
    FixedFft::computeBands(snap, n, out32);
    return true;
}

void AudioEngine::onCallStarted() {
    if (state_ == Playing) {
        pausedByCall_ = true;
        pause();
    }
}

void AudioEngine::onCallEnded() {
    if (pausedByCall_) {
        pausedByCall_ = false;
        play();
    }
}

void AudioEngine::onSinkInterrupted() {
    if (state_ == Playing) {
        pausedByCall_ = true;
        pause();
    }
}

void AudioEngine::onHwInitialized(qint64 durMs) {
    hwCachedDurMs_ = durMs;
    emit durationChanged(durMs);
}

void AudioEngine::onHwFinished() {
    if (!currentTrack().path.isEmpty()) emit trackCompleted(currentTrack().path);
    if (sleepAfterTrack_) {
        sleepAfterTrack_ = false;
        stop();
        emit sleepChanged(0, false);
        return;
    }
    next(false);
}

void AudioEngine::onHwError(const QString &msg) {
    ++consecutiveErrors_;
    emit errorMessage(msg);
    if (consecutiveErrors_ < 5 && consecutiveErrors_ < queue_.size()) {
        next(false);
    } else {
        stop();
    }
}

void AudioEngine::onPollTick() {
    updateBufferingState();
    int tickMs = pollClock_.isValid() ? qBound(50, pollClock_.restart(), 2000) : 150;
    if (state_ == Playing) {
        updateSleepTimer(tickMs);
        sessionSaveAccumMs_ += tickMs;
        if (sessionSaveAccumMs_ >= 60000) {
            sessionSaveAccumMs_ = 0;
            saveSessionNow();
        }
    }

    if (hwPath_) {
        if (state_ == Playing && uiActive_) {
            qint64 p = positionMs();
            if (p - lastReportedPosMs_ >= 250 || p < lastReportedPosMs_) {
                lastReportedPosMs_ = p;
                emit positionChanged(p);
            }
        }
        return;
    }

    // Software-path stall watchdog: if the decoder produces nothing for 2.5 s,
    // fall back to the hardware (MMF) path when the format supports it.
    if (swWatchActive_ && state_ == Playing) {
        if (ring_.totalWrittenFrames() != swWatchFrames_) {
            swWatchActive_ = false;
        } else if (swWatchStart_.elapsed() > 2500) {
            swWatchActive_ = false;
            QString fn = QFileInfo(currentTrack().path).fileName();
            Log::warn(QString::fromLatin1("AudioEngine: SW decode stalled on %1, switching to HW path").arg(fn));
            if (DecoderFactory::isHardwareSupported(currentTrack().path)) {
                forceHw_ = true;
                openTrackInternal(queueIndex_, 0, true);
            } else {
                emit errorMessage(QString::fromUtf8("无法播放：") + fn + QString::fromUtf8("（软解无输出）"));
                next(false);
            }
            return;
        }
    }

    // Check decode errors
    int es = worker_.errorSeq();
    if (es != lastPolledErrorSeq_) {
        lastPolledErrorSeq_ = es;
        ++consecutiveErrors_;
        QString fn = QFileInfo(currentTrack().path).fileName();
        emit errorMessage(QString::fromUtf8("无法播放：") + fn + QLatin1String(" (") + worker_.lastError() + QLatin1String(")"));
        if (consecutiveErrors_ < 5 && consecutiveErrors_ < queue_.size()) {
            next(false);
        } else {
            stop();
        }
        return;
    }

    // Check track start / gapless transition
    int ss = worker_.startedSeq();
    if (ss != lastPolledStartSeq_) {
        lastPolledStartSeq_ = ss;
        consecutiveErrors_ = 0;
        int stTok = worker_.startedToken();
        if (nextPreloaded_ && stTok == preloadedToken_) {
            // Worker transitioned seamlessly to preloaded track!
            if (!currentTrack().path.isEmpty()) emit trackCompleted(currentTrack().path);
            if (sleepAfterTrack_) {
                sleepAfterTrack_ = false;
                stop();
                emit sleepChanged(0, false);
                return;
            }
            queueIndex_ = preloadedQueueIdx_;
            activeToken_ = stTok;
            if (mode_ == Shuffle && !shuffleOrder_.isEmpty()) {
                int p = shuffleOrder_.indexOf(queueIndex_);
                if (p >= 0) shufflePos_ = p;
            }
            nextPreloaded_ = false;
            scheduleNextForGapless();
            emit trackChanged(queueIndex_);
        }
        emit durationChanged(worker_.currentDurationMs());
    }

    // Check audible EOF (worker reached EOF AND ring drained)
    if (state_ == Playing && worker_.isEofReached() && ring_.availableRead() == 0) {
        if (!currentTrack().path.isEmpty()) emit trackCompleted(currentTrack().path);
        if (sleepAfterTrack_) {
            sleepAfterTrack_ = false;
            stop();
            emit sleepChanged(0, false);
            return;
        }
        next(false);
        return;
    }

    if (state_ == Playing && uiActive_) {
        qint64 p = positionMs();
        if (p - lastReportedPosMs_ >= 250 || p < lastReportedPosMs_) {
            lastReportedPosMs_ = p;
            emit positionChanged(p);
        }
    }
}

void AudioEngine::saveSessionNow() {
    if (!Settings::instance().resumeOnStart) return;
    SessionState ss;
    for (int i = 0; i < queue_.size(); ++i) ss.queuePaths << queue_[i].path;
    ss.queueIndex = queueIndex_;
    ss.positionMs = positionMs();
    ss.playbackMode = (int)mode_;
    ss.save(Paths::sessionFile());
}

bool AudioEngine::restoreSession() {
    if (!Settings::instance().resumeOnStart) return false;
    SessionState ss;
    if (!ss.load(Paths::sessionFile())) return false;
    QVector<QueueTrack> tracks;
    for (int i = 0; i < ss.queuePaths.size(); ++i) {
        if (QFileInfo(ss.queuePaths[i]).exists()) {
            QueueTrack qt;
            qt.path = ss.queuePaths[i];
            qt.title = QFileInfo(qt.path).completeBaseName();
            tracks.append(qt);
        }
    }
    if (tracks.isEmpty()) return false;
    mode_ = (PlaybackMode)qBound(0, ss.playbackMode, 3);
    int idx = qBound(0, ss.queueIndex, tracks.size() - 1);
    queue_ = tracks;
    queueIndex_ = idx;
    rebuildShuffleOrder();
    return openTrackInternal(idx, ss.positionMs, false);
}

void AudioEngine::stepNullSinkForTest(int frames) {
    NullSink *ns = qobject_cast<NullSink*>(swSink_);
    if (ns) {
        // Decoding is pumped from the GUI thread now; emulate the timer.
        worker_.startWorker();
        for (int i = 0; i < 4; ++i) {
            if (!worker_.step()) break;
        }
        ns->drainStep(frames);
        onPollTick();
    }
}

} // namespace cr
