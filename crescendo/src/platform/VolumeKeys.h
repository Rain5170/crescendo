#ifndef CRESCENDO_PLATFORM_VOLUMEKEYS_H
#define CRESCENDO_PLATFORM_VOLUMEKEYS_H

#include <QObject>
#include <QTime>
#include <QTimer>

namespace cr {

class VolumeKeysSymbianImpl;

class VolumeKeys : public QObject {
    Q_OBJECT
public:
    enum MediaAction {
        ActionPlayPause = 0,
        ActionPlay,
        ActionPause,
        ActionStop,
        ActionNext,
        ActionPrev,
        ActionFastForward,
        ActionRewind
    };

    explicit VolumeKeys(QObject *parent = 0);
    ~VolumeKeys();

    // Must be called after QApplication / Symbian active scheduler exists.
    void start();
    void stop();

    bool isSymbianRemConActive() const;

signals:
    void mediaCommand(int action);

protected:
    bool eventFilter(QObject *watched, QEvent *event);

private slots:
    void onRepeatTimeout();
    void onClickTimeout();

private:
    friend class VolumeKeysSymbianImpl;
    void handleRemConVolume(int dir, int buttonAct);
    void handleRemConMedia(MediaAction act, bool isPausePlayClick);

    VolumeKeysSymbianImpl *symbian_;
    QTimer *repeatTimer_;
    QTimer *clickTimer_;
    int repeatDir_;
    int repeatCount_;
    int pendingClicks_;
    QTime lastRemConVolTime_;
    bool remConHasFired_;
    bool installed_;
};

} // namespace cr

#endif // CRESCENDO_PLATFORM_VOLUMEKEYS_H
