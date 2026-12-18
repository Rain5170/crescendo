#ifndef CRESCENDO_UI_WIDGETS_NAVSTACK_H
#define CRESCENDO_UI_WIDGETS_NAVSTACK_H

#include <QPixmap>
#include <QTime>
#include <QTimer>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class NavStack : public QWidget {
    Q_OBJECT
public:
    explicit NavStack(QWidget *parent = 0);
    ~NavStack();

    void setRoot(Page *rootPage);
    void push(Page *page, bool animate = true);
    bool pop(bool animate = true);
    void popToHome(bool animate = true);

    Page *currentPage() const;
    int depth() const;

signals:
    void currentChanged(Page *page);

protected:
    void resizeEvent(QResizeEvent *e);
    void paintEvent(QPaintEvent *e);

private slots:
    void onAnimTick();

private:
    void startSlide(Page *from, Page *to, bool forward);
    void finishAnim();
    void syncGeometry();

    QVector<Page*> stack_;
    QTimer *animTimer_;
    QTime animStart_;
    int animDurationMs_;
    bool animating_;
    bool animForward_;
    QPixmap snapFrom_;
    QPixmap snapTo_;
    Page *animTarget_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_NAVSTACK_H
