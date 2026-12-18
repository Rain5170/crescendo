#ifndef CRESCENDO_AUDIO_OUTPUT_H
#define CRESCENDO_AUDIO_OUTPUT_H

#include <QObject>
#include <QString>
#include <QtGlobal>

namespace cr {

class PcmRing;

class AudioOutputSink : public QObject {
    Q_OBJECT
public:
    explicit AudioOutputSink(QObject *parent = 0) : QObject(parent) {}
    virtual ~AudioOutputSink() {}

    virtual bool open(PcmRing *ring, QString *errOut = 0) = 0;
    virtual void close() = 0;
    virtual void start() = 0;
    virtual void pause() = 0;
    virtual void resume() = 0;
    virtual bool isPlaying() const = 0;
    virtual int underrunCount() const = 0;

    virtual int currentToken() const = 0;
    virtual qint64 currentElapsedFrames() const = 0;

    // Forget the playback position (used after a seek, when the queued audio
    // has been thrown away and the ring restarts at a new marker).
    virtual void resetPosition() {}

signals:
    void interrupted();
};

} // namespace cr

#endif // CRESCENDO_AUDIO_OUTPUT_H
