#ifndef CRESCENDO_AUDIO_SYMBIANMMFPLAYER_H
#define CRESCENDO_AUDIO_SYMBIANMMFPLAYER_H

#include <QObject>
#include <QString>

#ifdef __SYMBIAN32__
#include <mdaaudiosampleplayer.h>
#endif

namespace cr {

#ifdef __SYMBIAN32__
class SymbianMmfPlayer : public QObject, public MMdaAudioPlayerCallback {
#else
class SymbianMmfPlayer : public QObject {
#endif
    Q_OBJECT
public:
    explicit SymbianMmfPlayer(QObject *parent = 0);
    ~SymbianMmfPlayer();

    bool open(const QString &path, QString *errOut = 0);
    void close();
    void play();
    void pause();
    void stop();
    bool seekToMs(qint64 ms);

    bool isPlaying() const { return playing_; }
    bool isOpen() const { return ready_; }
    qint64 durationMs() const { return durationMs_; }
    qint64 positionMs() const;

#ifdef __SYMBIAN32__
    void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds &aDuration);
    void MapcPlayComplete(TInt aError);
#endif

signals:
    void initialized(qint64 durationMs);
    void finished();
    void interrupted();
    void errorOccurred(const QString &msg);

private:
    static void onVolumeHook(void *ctx);
    void applyVolume();

    bool ready_;
    bool playing_;
    bool playPending_;
    qint64 durationMs_;
    qint64 lastPosMs_;

#ifdef __SYMBIAN32__
    CMdaAudioPlayerUtility *player_;
#endif
};

} // namespace cr

#endif // CRESCENDO_AUDIO_SYMBIANMMFPLAYER_H
