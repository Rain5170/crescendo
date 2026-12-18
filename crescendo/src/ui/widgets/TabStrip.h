#ifndef CRESCENDO_UI_WIDGETS_TABSTRIP_H
#define CRESCENDO_UI_WIDGETS_TABSTRIP_H

#include <QRect>
#include <QStringList>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class TabStrip : public QWidget {
    Q_OBJECT
public:
    explicit TabStrip(QWidget *parent = 0);

    void setTabs(const QStringList &tabs);
    void setCurrentIndex(int index);
    int currentIndex() const { return current_; }
    int preferredHeight() const;

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                          const QString &prefix = QLatin1String("Tabs")) const;

signals:
    void tabSelected(int index);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void updateRects();

    QStringList tabs_;
    QVector<QRect> rects_;
    int current_;
    int pressed_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_TABSTRIP_H
