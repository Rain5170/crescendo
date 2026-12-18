#ifndef CRESCENDO_UI_WIDGETS_CONTEXTMENU_H
#define CRESCENDO_UI_WIDGETS_CONTEXTMENU_H

#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>
#include "ui/Icons.h"
#include "ui/widgets/Page.h"

namespace cr {

struct ContextAction {
    int id;
    QString text;
    Icons::Id icon;
    bool destructive;

    ContextAction() : id(0), icon(Icons::More), destructive(false) {}
    ContextAction(int i, const QString &t, Icons::Id ic = Icons::More, bool dest = false)
        : id(i), text(t), icon(ic), destructive(dest) {}
};

class ContextMenu : public QWidget {
    Q_OBJECT
public:
    explicit ContextMenu(QWidget *parent = 0);

    void open(const QString &title, const QVector<ContextAction> &actions);
    void closeMenu();

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void actionTriggered(int id);
    void dismissed();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void relayout();
    QVector<ContextAction> visibleActions() const;

    QString title_;
    QVector<ContextAction> actions_;
    bool expanded_;
    QRect cardRect_;
    QRect titleRect_;
    QVector<QRect> itemRects_;
    QVector<int> itemMap_; // -1 = "More...", >=0 index in actions_
    int pressed_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_CONTEXTMENU_H
