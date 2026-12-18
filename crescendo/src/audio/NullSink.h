#ifndef CRESCENDO_AUDIO_NULLSINK_H
#define CRESCENDO_AUDIO_NULLSINK_H

#include "audio/Output.h"
#include "audio/PcmRing.h"
#include <QTimer>

namespace cr {

class NullSink : public AudioOutputSink {
    Q_OBJECT
public:
    explicit NullSink(bool realtime = false, QObject *parent = 0);
    ~NullSink();

    bool open(PcmRing *ring, QString *errOut = 0);
    void close();
    void start();
    void pause();
    void resume();
    bool isPlaying() const { return playing_; }
    int underrunCount() const { return underruns_; }

    int currentToken() const { return curToken_; }
    qint64 currentElapsedFrames() const { return curElapsedFrames_; }

    // Synchronous drain helper for fast unit tests.
    int drainStep(int frames = 2048);

private slots:
    void onTick();

private:
    PcmRing *ring_;
    bool realtime_;
    bool playing_;
    bool prebuffered_;
    int underruns_;
    int curToken_;
    qint64 curElapsedFrames_;
    QTimer *timer_;
    qint16 buf_[2048 * 2];
};

} // namespace cr

#endif // CRESCENDO_AUDIO_NULLSINK_H
