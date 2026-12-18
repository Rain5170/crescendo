#ifndef CRESCENDO_UI_WIDGETS_TOUCHLIST_H
#define CRESCENDO_UI_WIDGETS_TOUCHLIST_H

#include <QPixmap>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include "ui/Icons.h"
#include "ui/widgets/Page.h"

namespace cr {

struct TouchListItem {
    QString id;
    QString title;
    QString subtitle;
    QString badge;
    QString albumKey;
    QPixmap icon;
    bool active;
    bool playing;   // row belongs to the current playback session
    bool accent;
    bool hasRightAction;
    QString rightActionText;   // empty => draw rightActionIcon instead
    Icons::Id rightActionIcon;
    int userData;
    mutable QString cachedElTitle;
    mutable QString cachedElSub;
    mutable int cachedTextW;
    mutable quint32 cachedFontKey;
    mutable int cachedBadgeW;      // badge text is immutable after setItems
    mutable int cachedBadgeFontPx;

    TouchListItem()
        : active(false), playing(false), accent(false), hasRightAction(false),
          rightActionIcon(Icons::MoreVertical), userData(0),
          cachedTextW(-1), cachedFontKey(0), cachedBadgeW(-1), cachedBadgeFontPx(-1) {}
};

class TouchList : public QWidget {
    Q_OBJECT
public:
    explicit TouchList(QWidget *parent = 0);

    void setItems(const QVector<TouchListItem> &items);
    void setActiveIndex(int activeIdx, bool playing);
    void setActiveById(const QString &id, bool playing);
    void clear();
    int count() const { return items_.size(); }
    const TouchListItem &itemAt(int idx) const { return items_[idx]; }

    void setReorderMode(bool enabled);
    bool reorderMode() const { return reorderMode_; }

    void setEmptyText(const QString &text);
    void setRowHeight(int px);
    void setShowAlbumCover(bool show);
    void setScrollY(int y);
    int scrollY() const { return scrollY_; }

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                          const QString &prefix = QLatin1String("List")) const;

signals:
    void itemActivated(int index);
    void itemLongPressed(int index);
    void itemRightActionClicked(int index);
    void itemMoveRequested(int fromIndex, int toIndex);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseMoveEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void wheelEvent(QWheelEvent *e);
    void resizeEvent(QResizeEvent *e);
    void hideEvent(QHideEvent *e);

private slots:
    void onLongPress();
    void onInertiaTick();

private:
    int rowHeightActual() const;
    int maxScroll() const;
    int indexAtY(int y) const;
    QRect rowRect(int index) const;
    QRect rightBtnRect(const QRect &rr) const;
    QRect moveUpRect(const QRect &rr) const;
    QRect moveDownRect(const QRect &rr) const;
    void clampScroll();

    QVector<TouchListItem> items_;
    QString emptyText_;
    int rowHeightOverride_;
    bool showAlbumCover_;
    bool reorderMode_;

    int scrollY_;
    int pressedIdx_;
    int pressedPart_; // 0=row, 1=rightBtn, 2=moveUp, 3=moveDown
    int pressY_;
    int lastY_;
    int dragStartScroll_;
    bool dragged_;
    float velocityY_;

    QTimer *longPressTimer_;
    QTimer *inertiaTimer_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_TOUCHLIST_H
