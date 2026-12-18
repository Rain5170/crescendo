#ifndef CRESCENDO_UI_PAGES_COVERFLOWPAGE_H
#define CRESCENDO_UI_PAGES_COVERFLOWPAGE_H

#include "ui/widgets/Page.h"
#include "library/LibraryIndex.h"
#include <QPixmap>
#include <QTimer>

namespace cr {

class CoverFlowPage : public Page {
    Q_OBJECT
public:
    explicit CoverFlowPage(LibraryIndex *lib, QWidget *parent = 0);

    QString pageId() const { return QLatin1String("coverflow"); }
    QString breadcrumb() const;
    void relayout();
    void onShown();

signals:
    void albumActivated(const QString &albumKey);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseMoveEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private slots:
    void refreshAlbums();
    void onAnimTick();

private:
    LibraryIndex *lib_;
    QVector<AlbumGroup> albums_;
    float floatIdx_;
    int targetIdx_;
    float velocity_;
    bool dragging_;
    int pressX_;
    int lastX_;
    float dragStartIdx_;
    QTimer *animTimer_;

    QRect carouselRect_;
    QRect titleRect_;
    QRect btnPrev_;
    QRect btnOpen_;
    QRect btnNext_;
    int pressedBtn_; // 1=prev, 2=open, 3=next

    // Title/artist block is rasterised once per stored album instead of being
    // re-laid-out on every animation frame (font layout is expensive on S60).
    QPixmap infoPix_;
    QString infoKey_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_COVERFLOWPAGE_H
