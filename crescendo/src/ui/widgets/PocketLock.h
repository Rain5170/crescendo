#ifndef CRESCENDO_UI_WIDGETS_POCKETLOCK_H
#define CRESCENDO_UI_WIDGETS_POCKETLOCK_H

#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class PocketLock : public QWidget {
    Q_OBJECT
public:
    explicit PocketLock(QWidget *parent = 0);

    void setTrackInfo(const QString &title, const QString &artist);
    void lock();

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void unlocked();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void updateRects();

    QString title_;
    QString artist_;
    QRect unlockRect_;
    QRect titleRect_;
    QRect hintRect_;
    bool pressed_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_POCKETLOCK_H
