#ifndef CRESCENDO_AUDIO_DECODEWORKER_H
#define CRESCENDO_AUDIO_DECODEWORKER_H

#include <QAtomicInt>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QVector>
#include "audio/Decoder.h"
#include "audio/PcmRing.h"
#include "audio/Resampler.h"
#include "dsp/DspChain.h"

namespace cr {

struct WorkerTrackSpec {
    QString path;
    int token;
    qint64 cueStartMs;
    qint64 cueEndMs;
    ReplayGainInfo replayGain;
    bool hasCustomRg;

    WorkerTrackSpec()
        : token(0), cueStartMs(0), cueEndMs(-1), hasCustomRg(false) {}
};

// Software decoder, pumped from the GUI thread.
//
// History: this used to be a QThread. On the target device (S60 5th,
// Qt 4.7.3) QThread::start() silently failed, so run() never executed, the
// PCM ring stayed empty and WAV/MP3 only "played" through the hardware MMF
// fallback (which left the spectrum visualiser with nothing to read). A
// native RThread replacement stopped the application from launching at all.
// The library scanner hit exactly the same wall earlier and was fixed by
// turning it into a time-sliced state machine driven by a QTimer on the GUI
// thread; the decoder now uses the same proven pattern. AudioEngine calls
// step() from a short timer while a software track is playing, and each call
// performs a bounded amount of work.
class DecodeWorker : public QObject {
    Q_OBJECT
public:
    explicit DecodeWorker(PcmRing *ring, DspChain *dsp, QObject *parent = 0);
    ~DecodeWorker();

    void startWorker();
    void stopWorker();
    bool isRunning() const { return started_; }

    void postOpen(const WorkerTrackSpec &spec, qint64 seekMs = 0);
    void postSetNext(const WorkerTrackSpec &spec);
    void postClearNext();
    void postSeek(qint64 ms);
    void postPause(bool paused);
    void postCloseTrack();
    void notifyDspUpdated();

    // Perform one bounded unit of work. Returns false when there is nothing
    // more that can be done right now (ring full, paused, EOF, no track).
    bool step();

    // Execute queued commands (open/seek/close) right now, without decoding.
    // Used when the engine must know the ring has really been flushed, e.g.
    // before dropping the audio device queue on a seek.
    void applyPendingCommands();
    bool hasPendingCommand() const;

    // Polled state (no per-block signals)
    int currentToken() const { return activeToken_; }
    qint64 currentDurationMs() const;
    int sampleRate() const { return fmtSampleRate_; }
    int channels() const { return fmtChannels_; }
    int bitsPerSample() const { return fmtBits_; }
    int bitrateKbps() const { return fmtBitrate_; }
    bool isVbr() const { return fmtIsVbr_ != 0; }
    QString codecName() const;
    qint64 baseFrameOffsetMs() const;
    bool isEofReached() const { return eofReached_ != 0; }
    int errorSeq() const { return errorSeq_; }
    QString lastError() const;
    int startedSeq() const { return startedSeq_; }
    int startedToken() const { return startedToken_; }

private:
    enum CmdType {
        CmdNone = 0,
        CmdOpen,
        CmdSeek,
        CmdClose,
        CmdQuit
    };

    CmdType takePendingCmd(WorkerTrackSpec *spec, qint64 *seekMs);
    bool flushPendingOut();
    bool openDecoderForSpec(const WorkerTrackSpec &spec, qint64 seekMs, bool resetDsp);
    void closeCurrentDecoder();
    void setInfoFromFormat(const AudioFormat &f, const WorkerTrackSpec &spec);

    PcmRing *ring_;
    DspChain *dsp_;
    Resampler resampler_;

    AudioDecoder *decoder_;
    WorkerTrackSpec curSpec_;
    qint64 cueStartFrame_;
    qint64 cueEndFrame_;
    qint64 srcBaseFrame_;
    int srcSampleRate_;

    // Leftover resampled PCM from a partially written chunk.
    QVector<qint16> pendingOut_;
    int pendingOutFrames_;
    int pendingOutOff_;

    mutable QMutex cmdMutex_;
    CmdType pendingCmd_;
    WorkerTrackSpec pendingSpec_;
    qint64 pendingSeekMs_;
    bool hasNextSpec_;
    WorkerTrackSpec nextSpec_;
    bool paused_;

    mutable QMutex infoMutex_;
    QString codecStr_;
    QString lastErrStr_;
    qint64 durationMs_;
    qint64 basePosMs_;

    QAtomicInt activeToken_;
    QAtomicInt fmtSampleRate_;
    QAtomicInt fmtChannels_;
    QAtomicInt fmtBits_;
    QAtomicInt fmtBitrate_;
    QAtomicInt fmtIsVbr_;
    QAtomicInt eofReached_;
    QAtomicInt errorSeq_;
    QAtomicInt startedSeq_;
    QAtomicInt startedToken_;
    QAtomicInt dspDirty_;

    bool started_;

    // Scratch buffers reused across chunks.
    QVector<qint32> pcm24_;
    QVector<qint32> resamp24_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_DECODEWORKER_H
