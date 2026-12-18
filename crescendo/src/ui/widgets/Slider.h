#ifndef CRESCENDO_UI_WIDGETS_SLIDER_H
#define CRESCENDO_UI_WIDGETS_SLIDER_H

#include <QString>
#include <QVector>
#include <QWidget>
#include "ui/widgets/Page.h"

namespace cr {

class Slider : public QWidget {
    Q_OBJECT
public:
    explicit Slider(QWidget *parent = 0);

    void setRange(int minVal, int maxVal);
    void setValue(int val);
    int value() const { return value_; }
    void setLabel(const QString &label);
    void setValueText(const QString &txt);
    void setVertical(bool v);
    void setReadOnly(bool ro);
    bool isReadOnly() const { return readOnly_; }
    bool isDragging() const { return dragging_; }

    int preferredHeight() const;

    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                          const QString &prefix = QLatin1String("Slider")) const;

signals:
    void sliderMoved(int value);
    void sliderReleased(int value);
    void valueChanged(int value);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseMoveEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private:
    int valueFromPos(const QPoint &pt) const;
    QRect trackRect() const;

    int min_;
    int max_;
    int value_;
    QString label_;
    QString valueText_;
    bool vertical_;
    bool dragging_;
    bool readOnly_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_SLIDER_H
