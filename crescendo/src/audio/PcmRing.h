#ifndef CRESCENDO_AUDIO_PCMRING_H
#define CRESCENDO_AUDIO_PCMRING_H

#include <QAtomicInt>
#include <QMutex>
#include <QVector>
#include <QtGlobal>

namespace cr {

// Lock-protected ring buffer holding stereo int16 frames at 44100 Hz,
// plus track-boundary markers and a 512-frame spectrum snapshot buffer.
class PcmRing {
public:
    // ~1.5 s at 44100 Hz. A deep buffer is what keeps playback smooth while
    // the UI thread is busy painting (page transitions, orientation change,
    // cover flow): the sink keeps draining while the decoder pump waits for
    // CPU, and one-off UI stalls up to about a second cost nothing.
    enum { CapacityFrames = 65536, SpectrumFrames = 512 };

    struct TrackMarker {
        qint64 streamFrame;     // cumulative written frame at which track begins
        int token;              // caller track token
        qint64 startFrameInSrc; // starting frame in source track
        int srcSampleRate;
    };

    PcmRing();
    ~PcmRing();

    void clear();

    int availableRead() const;
    int availableWrite() const;

    // Producer: write stereo int16 frames. Returns frames written.
    int write(const qint16 *interleavedStereo, int frames);
    void pushMarker(const TrackMarker &m);

    // Consumer: read up to `frames` stereo int16 frames. Returns frames read.
    // Updates outCurrentToken / outCurrentSrcFrame if a marker was crossed.
    int read(qint16 *outStereo, int frames,
             int *outToken = 0, qint64 *outTrackElapsedOutFrames = 0);

    // Copy latest <= 512 stereo frames for FFT visualizer.
    int copySpectrumSnapshot(qint16 *out512Stereo) const;

    // Peak level (0..255) of everything consumed since the previous call,
    // per channel. Only accumulated when standby meters are active.
    void setPeaksEnabled(bool on) { peaksEnabled_ = on ? 1 : 0; }
    void takeRecentPeaks(int *peakLeft, int *peakRight);

    qint64 totalWrittenFrames() const;
    qint64 totalReadFrames() const;

    void setEof(bool eof) { eof_ = eof ? 1 : 0; }
    bool isEof() const { return eof_ != 0; }

private:
    mutable QMutex mutex_;
    qint16 *buf_;
    int head_;
    int tail_;
    int count_;
    qint64 writtenFrames_;
    qint64 readFrames_;

    QVector<TrackMarker> markers_;
    int activeToken_;
    qint64 activeStartStreamFrame_;

    int peakL_;
    int peakR_;
    QAtomicInt peaksEnabled_;
    QAtomicInt eof_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_PCMRING_H
