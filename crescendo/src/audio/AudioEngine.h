#ifndef CRESCENDO_AUDIO_AUDIOENGINE_H
#define CRESCENDO_AUDIO_AUDIOENGINE_H

#include <QObject>
#include <QString>
#include <QTime>
#include <QTimer>
#include <QVector>
#include "audio/DecodeWorker.h"
#include "audio/Output.h"
#include "audio/PcmRing.h"
#include "audio/SymbianMmfPlayer.h"
#include "dsp/DspChain.h"

namespace cr {

struct QueueTrack {
    QString path;
    QString title;
    QString artist;
    QString album;
    QString albumKey;
    qint64 cueStartMs;
    qint64 cueEndMs;
    ReplayGainInfo replayGain;
    bool hasCustomRg;

    QueueTrack() : cueStartMs(0), cueEndMs(-1), hasCustomRg(false) {}
};

class AudioEngine : public QObject {
    Q_OBJECT
public:
    enum State {
        Stopped = 0,
        Playing,
        Paused
    };

    enum PlaybackMode {
        Sequential = 0,
        ListLoop = 1,
        SingleLoop = 2,
        Shuffle = 3
    };

    explicit AudioEngine(bool useNullSink = false, bool fastNullSink = false, QObject *parent = 0);
    ~AudioEngine();

    // Queue management
    void setQueue(const QVector<QueueTrack> &tracks, int startIndex = 0, bool autoPlay = true);
    void insertNext(const QueueTrack &track);
    void enqueue(const QueueTrack &track);
    void removeFromQueue(int index);
    void moveInQueue(int fromIndex, int toIndex);
    void clearQueue();

    const QVector<QueueTrack> &queue() const { return queue_; }
    int queueIndex() const { return queueIndex_; }
    QueueTrack currentTrack() const;

    // Transport controls
    bool playIndex(int index, qint64 seekMs = 0, bool autoPlay = true);
    void play();
    void pause();
    void togglePlayPause();
    void stop();
    void next(bool userInitiated = true);
    void prev();
    bool seekToMs(qint64 ms);

    // Mode & sleep timer
    void setPlaybackMode(PlaybackMode m);
    PlaybackMode playbackMode() const { return mode_; }
    void setSleepTimer(int minutes); // 0=off, -1=after current track, >0=minutes
    int sleepRemainingSeconds() const;
    bool sleepAfterTrack() const { return sleepAfterTrack_; }

    // State & track info
    State state() const { return state_; }
    qint64 positionMs() const;
    qint64 durationMs() const;
    int sampleRate() const;
    int channels() const;
    int bitsPerSample() const;
    int bitrateKbps() const;
    bool isVbr() const;
    QString codecName() const;
    bool isHardwarePath() const { return hwPath_; }
    int underrunCount() const;

    DspChain &dsp() { return dsp_; }
    void notifyDspChanged();

    // 32 frequency bars (0..255) for idle visualizer
    bool copySpectrumBands(quint8 *out32);

    // Peak levels (0..255) for the standby L/R meters. Returns false when the
    // software path is not producing PCM (hardware path / stopped).
    void setMetersActive(bool on) { ring_.setPeaksEnabled(on); }
    void setUiActive(bool active);
    bool uiActive() const { return uiActive_; }
    bool copyLevels(int *left, int *right);

    // How much decoded audio is queued ahead of the sink, in milliseconds.
    int bufferedMs() const;

    // Spec section 1: process-wide "the audio path needs the CPU right now"
    // flag. UI animations consult it and drop their frame instead of stealing
    // time from the decoder. Set by the engine on every poll tick.
    static bool audioStarved();
    bool isBuffering() const { return buffering_; }

    // Call interruption hooks
    void onCallStarted();
    void onCallEnded();

    // Session persistence
    void saveSessionNow();
    bool restoreSession();

    // Direct synchronous test helper for unit tests with NullSink
    void stepNullSinkForTest(int frames = 2048);

signals:
    void stateChanged(int state);
    void bufferingChanged(bool buffering);
    void trackChanged(int queueIndex);
    void positionChanged(qint64 ms);
    void durationChanged(qint64 ms);
    void errorMessage(const QString &msg);
    void trackCompleted(const QString &path);
    void sleepChanged(int remainingSec, bool afterTrack);

private slots:
    void onPollTick();
    void onDecodeTick();
    void onPumpIdle();
    void onSinkInterrupted();
    void onHwInitialized(qint64 durMs);
    void onHwFinished();
    void onHwError(const QString &msg);

private:
    bool openTrackInternal(int index, qint64 seekMs, bool autoPlay);
    void rebuildShuffleOrder();
    int computeNextIndex(bool wrapForSequential);
    int computePrevIndex();
    void scheduleNextForGapless();
    void updateTimerRates();
    int pumpOnce(int budgetMs, int maxSteps);
    void updateBufferingState();
    void ensureSwSinkOpen();
    void closeAllBackends();
    void updateSleepTimer(int elapsedMs);

    PcmRing ring_;
    DspChain dsp_;
    DecodeWorker worker_;
    AudioOutputSink *swSink_;
    SymbianMmfPlayer *hwPlayer_;
    bool useNullSink_;
    bool fastNullSink_;
    bool hwPath_;

    QVector<QueueTrack> queue_;
    QVector<int> shuffleOrder_;
    int shufflePos_;
    int queueIndex_;

    State state_;
    PlaybackMode mode_;
    int nextToken_;
    int activeToken_;
    int lastPolledErrorSeq_;
    int lastPolledStartSeq_;
    int consecutiveErrors_;
    bool nextPreloaded_;
    int preloadedQueueIdx_;
    int preloadedToken_;
    bool pausedByCall_;
    qint64 lastReportedPosMs_;
    qint64 hwCachedPosMs_;
    qint64 hwCachedDurMs_;

    int sleepRemainingMs_;
    bool sleepAfterTrack_;
    int sessionSaveAccumMs_;
    bool uiActive_;
    QTime pollClock_;
    QTimer *pollTimer_;
    QTimer *decodeTimer_;
    QTimer *pumpIdle_;
    bool buffering_;

    // Software-path stall watchdog + hardware (MMF) fallback.
    QTime lastSeekAt_;
    QTime swWatchStart_;
    qint64 swWatchFrames_;
    bool swWatchActive_;
    bool forceHw_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_AUDIOENGINE_H
