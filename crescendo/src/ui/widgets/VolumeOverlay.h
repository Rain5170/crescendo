#ifndef CRESCENDO_UI_WIDGETS_VOLUMEOVERLAY_H
#define CRESCENDO_UI_WIDGETS_VOLUMEOVERLAY_H

#include <QRect>
#include <QTimer>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class VolumeOverlay : public QWidget {
    Q_OBJECT
public:
    explicit VolumeOverlay(QWidget *parent = 0);

    void showVolume(int level, bool muted);
    void forceShowForShot(int level, bool muted);
    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseMoveEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private slots:
    void onHideTimer();

private:
    void updateRects();
    void applyBarPos(const QPoint &pt);

    int level_;
    bool muted_;
    QTimer *hideTimer_;
    QRect cardRect_;
    QRect muteRect_;
    QRect barRect_;
    QRect pctRect_;
    bool draggingBar_;
    bool pressedMute_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_VOLUMEOVERLAY_H
