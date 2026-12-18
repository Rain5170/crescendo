#ifndef CRESCENDO_PLATFORM_VOLUMECONTROLLER_H
#define CRESCENDO_PLATFORM_VOLUMECONTROLLER_H

#include <QObject>

namespace cr {

class VolumeController : public QObject {
    Q_OBJECT
public:
    static VolumeController &instance();

    int level() const; // 0..100
    bool isMuted() const;
    int stepSize() const; // 5 or 10

    void setLevel(int level, bool showOverlay = true);
    void stepUp(bool showOverlay = true);
    void stepDown(bool showOverlay = true);
    void setMuted(bool muted, bool showOverlay = true);
    void toggleMute(bool showOverlay = true);
    void setStepSize(int step);

    // Sleep-timer fade gain in Q15 (0..32768).
    void setFadeQ15(int fadeQ15);
    int fadeQ15() const;

    // Split desired volume into integer hardware volume [0..maxHw] and
    // Q15 software fine gain [0..32768] for smooth 1% steps on Symbian.
    void computeSplitVolume(int maxHw, int &outHw, int &outSwQ15) const;

    // Effective Q15 gain when no hardware volume control is used (e.g. desktop).
    int effectiveQ15() const;

    // Register a single active audio output callback target.
    typedef void (*ApplyFn)(void *ctx);
    void registerSink(ApplyFn fn, void *ctx);
    void unregisterSink(void *ctx);

    void loadFromSettings();

signals:
    void volumeChanged(int level, bool muted, bool showOverlay);

private:
    VolumeController();
    void notifyAndPersist(bool showOverlay);

    int level_;
    int stepSize_;
    bool muted_;
    int fadeQ15_;
    ApplyFn sinkFn_;
    void *sinkCtx_;
};

} // namespace cr

#endif // CRESCENDO_PLATFORM_VOLUMECONTROLLER_H
