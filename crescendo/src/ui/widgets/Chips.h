#ifndef CRESCENDO_UI_WIDGETS_CHIPS_H
#define CRESCENDO_UI_WIDGETS_CHIPS_H

#include <QRect>
#include <QStringList>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class Chips : public QWidget {
    Q_OBJECT
public:
    explicit Chips(QWidget *parent = 0);

    void setOptions(const QStringList &options);
    void setSelectedIndex(int idx);
    int selectedIndex() const { return selected_; }
    int preferredHeightForWidth(int w) const;

    // Optional heading shown above the chips: a bold title line plus a
    // dimmed one-line description of what the option controls.
    void setTitle(const QString &title, const QString &detail = QString());
    int headerHeight() const;

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                          const QString &prefix = QLatin1String("Chips")) const;

signals:
    void selectedChanged(int index);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    void layoutChips(int w, QVector<QRect> &out, int &totalH) const;

    QString title_;
    QString detail_;
    QStringList options_;
    QVector<QRect> rects_;
    int selected_;
    int pressed_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_CHIPS_H
