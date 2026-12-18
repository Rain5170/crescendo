#ifndef CRESCENDO_AUDIO_DESKTOPAUDIOSINK_H
#define CRESCENDO_AUDIO_DESKTOPAUDIOSINK_H

#include "audio/Output.h"
#include "audio/PcmRing.h"
#include <QMutex>
#include <QTimer>

namespace cr {

// Desktop audio sink powered by Windows waveOut (winmm) so it works
// out-of-the-box with Qt 4.8.7 without QtMultimedia dependencies.
class DesktopAudioSink : public AudioOutputSink {
    Q_OBJECT
public:
    enum { BlockFrames = 2048, NumBuffers = 4 };

    explicit DesktopAudioSink(QObject *parent = 0);
    ~DesktopAudioSink();

    bool open(PcmRing *ring, QString *errOut = 0);
    void close();
    void start();
    void pause();
    void resume();
    bool isPlaying() const { return playing_; }
    int underrunCount() const { return underruns_; }

    int currentToken() const { return curToken_; }
    qint64 currentElapsedFrames() const { return curElapsedFrames_; }

private slots:
    void pump();

private:
    void fillBuffer(int idx);

    PcmRing *ring_;
    bool playing_;
    int underruns_;
    int curToken_;
    qint64 curElapsedFrames_;
    QTimer *timer_;
    void *hWaveOut_;
    void *headers_;
    qint16 *bufs_[NumBuffers];
    bool inUse_[NumBuffers];
};

} // namespace cr

#endif // CRESCENDO_AUDIO_DESKTOPAUDIOSINK_H
