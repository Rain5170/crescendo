#ifndef CRESCENDO_UI_WIDGETS_SWITCH_H
#define CRESCENDO_UI_WIDGETS_SWITCH_H

#include <QString>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class Switch : public QWidget {
    Q_OBJECT
public:
    explicit Switch(QWidget *parent = 0);

    void setText(const QString &title, const QString &subtitle = QString());
    // Convenience alias: title + one-line description of what the toggle controls.
    void setDetail(const QString &detail) { setText(title_, detail); }
    QString title() const { return title_; }
    void setChecked(bool checked);
    bool isChecked() const { return checked_; }
    int preferredHeight() const;

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                          const QString &prefix = QLatin1String("Switch")) const;

signals:
    void toggled(bool checked);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private:
    QString title_;
    QString subtitle_;
    bool checked_;
    bool pressed_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_SWITCH_H
