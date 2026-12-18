#ifndef CRESCENDO_UI_WIDGETS_IDLEOVERLAY_H
#define CRESCENDO_UI_WIDGETS_IDLEOVERLAY_H

#include <QColor>
#include <QPixmap>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include "library/Lrc.h"
#include "ui/widgets/Page.h"

class QPainter;

namespace cr {

class AudioEngine;

// Standby screen.
//
// This used to repaint a 32-band FFT spectrum over a full-screen gradient 20
// times a second, which cost more CPU than the audio decoder and made playback
// stutter. It now draws a stereo recorder-style level meter on top of a
// background pixmap that is rendered once, so a tick only repaints a couple of
// small rectangles plus the live lyric line and the numeric peak read-out.
class IdleOverlay : public QWidget {
    Q_OBJECT
public:
    explicit IdleOverlay(QWidget *parent = 0);

    void setEngine(AudioEngine *engine);
    void setTrackInfo(const QString &title, const QString &artist, const QString &albumKey);
    void setTrackPath(const QString &path);
    void startIdle();
    void stopIdle();
    void nudge();

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void dismissed();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private slots:
    void onTick();
    void onEngineStateChanged();

private:
    void refreshCover();
    void applyTickRate();
    void rebuildBackground();
    void drawMeters(QPainter &p) const;
    void drawLyric(QPainter &p) const;
    static int levelToSegments(int peak255);
    static double levelToDb(int peak255);
    static QString formatMaxDb(double db);

    AudioEngine *engine_;
    QString title_;
    QString artist_;
    QString albumKey_;
    QString currentPath_;
    bool coverDirty_;
    bool lrcDirty_;
    QVector<LrcLine> lrcLines_;
    int lrcActive_;
    QPixmap coverScaled_;
    int coverPx_;
    QPixmap bg_;
    quint32 styleKey_;
    QRect meterRect_;
    QRect headerRect_;
    QRect lyricRect_;
    int barLeft_;
    int segW_;
    int segGap_;
    int rowH_;
    int rowGap_;
    int scaleTopY_;
    int peakL_;
    int peakR_;
    int levelL_;
    int levelR_;
    double maxDbL_;
    double maxDbR_;
    // Memoised peak read-out (text + colour), rebuilt only when the 0.1 dB
    // value changes so the 60-90 ms meter tick does no string formatting.
    mutable int maxDbTenthCached_;
    mutable QString maxDbText_;
    mutable QColor maxDbColor_;
    int phase_;
    int idleTicks_;
    QTimer *timer_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_IDLEOVERLAY_H
