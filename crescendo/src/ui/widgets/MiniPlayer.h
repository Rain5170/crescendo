#ifndef CRESCENDO_UI_WIDGETS_MINIPLAYER_H
#define CRESCENDO_UI_WIDGETS_MINIPLAYER_H

#include <QPixmap>
#include <QRect>
#include <QString>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class MiniPlayer : public QWidget {
    Q_OBJECT
public:
    explicit MiniPlayer(QWidget *parent = 0);

    int preferredHeight() const;
    int coverSizePx() const;
    void setTrackInfo(const QString &title, const QString &artist, const QString &albumKey, bool playing);
    void setCoverPixmap(const QPixmap &pm);

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void playPauseClicked();
    void openNowPlayingClicked();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void updateRects();

    QString title_;
    QString artist_;
    QString albumKey_;
    QPixmap cover_;
    bool playing_;
    QRect barRect_;
    QRect coverRect_;
    QRect textRect_;
    QRect playBtnRect_;
    int pressedTarget_; // 0=none, 1=bar, 2=play
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_MINIPLAYER_H
