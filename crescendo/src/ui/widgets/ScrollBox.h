#ifndef CRESCENDO_UI_WIDGETS_SCROLLBOX_H
#define CRESCENDO_UI_WIDGETS_SCROLLBOX_H

#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class ScrollBox : public QWidget {
    Q_OBJECT
public:
    explicit ScrollBox(QWidget *parent = 0);

    QWidget *contentWidget() const { return content_; }
    void setContentHeight(int h);
    int scrollY() const { return scrollY_; }
    void setScrollY(int y);

    void registerLintTarget(QWidget *w, const QString &name);
    void clearLintTargets();
    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

protected:
    bool eventFilter(QObject *obj, QEvent *ev);
    void resizeEvent(QResizeEvent *e);
    void wheelEvent(QWheelEvent *e);
    void paintEvent(QPaintEvent *e);

private:
    struct Entry {
        QWidget *w;
        QString name;
    };

    void clampScroll();
    void installFiltersOnChildren();

    QWidget *content_;
    int contentH_;
    int scrollY_;
    bool tracking_;
    bool dragging_;
    int pressY_;
    int startScroll_;
    QWidget *pressTarget_;
    QVector<Entry> entries_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_SCROLLBOX_H
