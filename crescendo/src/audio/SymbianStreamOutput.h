#ifndef CRESCENDO_AUDIO_SYMBIANSTREAMOUTPUT_H
#define CRESCENDO_AUDIO_SYMBIANSTREAMOUTPUT_H

#include "audio/Output.h"
#include "audio/PcmRing.h"

#ifdef __SYMBIAN32__
#include <mdaaudiooutputstream.h>
#include <mda/common/audio.h>
#endif

namespace cr {

#ifdef __SYMBIAN32__
class SymbianStreamOutput : public AudioOutputSink, public MMdaAudioOutputStreamCallback {
#else
class SymbianStreamOutput : public AudioOutputSink {
#endif
    Q_OBJECT
public:
    enum { BlockFrames = 4096, MaxBuffers = 6 };

    explicit SymbianStreamOutput(QObject *parent = 0);
    ~SymbianStreamOutput();

    bool open(PcmRing *ring, QString *errOut = 0);
    void close();
    void start();
    void pause();
    void resume();
    bool isPlaying() const { return playing_; }
    int underrunCount() const { return underruns_; }

    int currentToken() const { return curToken_; }
    qint64 currentElapsedFrames() const { return curElapsedFrames_; }
    void resetPosition() { curElapsedFrames_ = 0; curToken_ = 0; }

#ifdef __SYMBIAN32__
    void MaoscOpenComplete(TInt aError);
    void MaoscBufferCopied(TInt aError, const TDesC8 &aBuffer);
    void MaoscPlayComplete(TInt aError);
#endif

private:
    static void onVolumeHook(void *ctx);
    void applyVolume();
    bool writeNextBlock(int bufIdx);
    void pumpQueue();
    int targetQueueDepth() const;
    void resetFreeBufs();
    int takeFreeBuf();
    void returnFreeBuf(int idx);
    bool isFreeBuf(int idx) const;

    PcmRing *ring_;
    bool playing_;
    bool opening_;
    int underruns_;
    int curToken_;
    qint64 curElapsedFrames_;
    int swGainQ15_;
    bool needFadeIn_;   // next block must fade in (declick after a starved block)

#ifdef __SYMBIAN32__
    CMdaAudioOutputStream *stream_;
    TMdaAudioDataSettings settings_;
    // Buffer pool. The queue is kept shallow while nothing is decoded yet
    // (otherwise the device would just play queued silence) and deepens as the
    // ring fills, so a busy GUI thread cannot starve the audio device.
    qint16 *pcmBuf_[MaxBuffers];
    TPtrC8 ptrs_[MaxBuffers];
    qint64 bufEndElapsed_[MaxBuffers];
    int bufToken_[MaxBuffers];
    int freeBufs_[MaxBuffers];
    int freeCount_;
#endif
};

} // namespace cr

#endif // CRESCENDO_AUDIO_SYMBIANSTREAMOUTPUT_H
