#ifndef CRESCENDO_UI_WIDGETS_TOPBAR_H
#define CRESCENDO_UI_WIDGETS_TOPBAR_H

#include <QRect>
#include <QString>
#include <QTimer>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class TopBar : public QWidget {
    Q_OBJECT
public:
    explicit TopBar(QWidget *parent = 0);

    void setBreadcrumb(const QString &text);
    void setCanGoBack(bool canBack);
    void setClockActive(bool on);
    int preferredHeight() const;

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void backClicked();
    void homeLongPressed();
    void searchClicked();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);
    void showEvent(QShowEvent *e);
    void hideEvent(QHideEvent *e);

private slots:
    void onClockTick();
    void onBackHold();

private:
    void updateRects();

    QString breadcrumb_;
    bool canGoBack_;
    QString clockText_;
    QRect backRect_;
    QRect searchRect_;
    QRect titleRect_;
    QRect clockRect_;
    int pressedBtn_; // 0=none, 1=back, 2=search
    QTimer *clockTimer_;
    QTimer *holdTimer_;
    bool holdFired_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_TOPBAR_H
