#include "ui/widgets/Slider.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

Slider::Slider(QWidget *parent)
    : QWidget(parent),
      min_(0), max_(100), value_(0),
      vertical_(false), dragging_(false), readOnly_(false) {}

void Slider::setRange(int minVal, int maxVal) {
    min_ = minVal;
    max_ = qMax(minVal + 1, maxVal);
    if (value_ < min_) value_ = min_;
    if (value_ > max_) value_ = max_;
    update();
}

void Slider::setValue(int val) {
    if (dragging_) return;
    if (val < min_) val = min_;
    if (val > max_) val = max_;
    if (val != value_) {
        value_ = val;
        update();
    }
}

void Slider::setLabel(const QString &label) {
    if (label_ == label) return;
    label_ = label;
    update();
}

void Slider::setValueText(const QString &txt) {
    if (valueText_ == txt) return;
    valueText_ = txt;
    update();
}

void Slider::setVertical(bool v) {
    if (vertical_ == v) return;
    vertical_ = v;
    update();
}

void Slider::setReadOnly(bool ro) {
    if (readOnly_ == ro) return;
    readOnly_ = ro;
    if (readOnly_) dragging_ = false;
    update();
}

int Slider::preferredHeight() const {
    if (vertical_) return qMax(Scale::px(140), Scale::minTouchPx() * 2);
    return label_.isEmpty() ? Scale::minTouchPx() : qMax(Scale::minTouchPx() + Scale::px(14), Scale::px(56));
}

QRect Slider::trackRect() const {
    int pad = Scale::px(12);
    if (vertical_) {
        int tw = Scale::px(8);
        return QRect((width() - tw) / 2, pad + Scale::px(14), tw, qMax(20, height() - 2 * pad - Scale::px(28)));
    }
    int y = label_.isEmpty() ? (height() / 2) : (height() * 68 / 100);
    int th = Scale::px(8);
    return QRect(pad, y - th / 2, qMax(20, width() - 2 * pad), th);
}

int Slider::valueFromPos(const QPoint &pt) const {
    QRect tr = trackRect();
    double frac = 0.0;
    if (vertical_) {
        if (tr.height() > 0) frac = (double)(tr.bottom() - pt.y()) / (double)tr.height();
    } else {
        if (tr.width() > 0) frac = (double)(pt.x() - tr.left()) / (double)tr.width();
    }
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;
    return min_ + qRound(frac * (double)(max_ - min_));
}

void Slider::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QRect tr = trackRect();
    double frac = (double)(value_ - min_) / (double)(max_ - min_);
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;

    if (!vertical_ && (!label_.isEmpty() || !valueText_.isEmpty())) {
        p.setFont(Scale::font(th.fontSub, false));
        p.setPen(th.text);
        int textH = qMax(Scale::px(20), height() / 2);
        p.drawText(QRect(tr.left(), 2, tr.width() * 65 / 100, textH), Qt::AlignVCenter | Qt::AlignLeft, label_);
        p.setPen(th.accent);
        p.drawText(QRect(tr.left() + tr.width() * 60 / 100, 2, tr.width() * 40 / 100, textH),
                   Qt::AlignVCenter | Qt::AlignRight,
                   valueText_.isEmpty() ? QString::number(value_) : valueText_);
    }

    int rad = Scale::px(4);
    p.setPen(Qt::NoPen);
    p.setBrush(th.panelAlt);
    p.drawRoundedRect(tr, rad, rad);

    QRect fill = tr;
    int knobX = tr.left(), knobY = tr.center().y();
    if (vertical_) {
        int fh = qRound(frac * (double)tr.height());
        fill = QRect(tr.left(), tr.bottom() - fh + 1, tr.width(), fh);
        knobX = tr.center().x();
        knobY = tr.bottom() - fh + 1;
    } else {
        int fw = qRound(frac * (double)tr.width());
        fill = QRect(tr.left(), tr.top(), fw, tr.height());
        knobX = tr.left() + fw;
        knobY = tr.center().y();
    }
    p.setBrush(readOnly_ ? th.disabled : th.accent);
    p.drawRoundedRect(fill, rad, rad);

    int kr = dragging_ ? Scale::px(12) : Scale::px(10);
    p.setPen(QPen(th.bg, Scale::px(2)));
    p.setBrush(readOnly_ ? th.disabled : (dragging_ ? th.highlight : th.accent));
    p.drawEllipse(QPoint(knobX, knobY), kr, kr);

    if (vertical_ && !label_.isEmpty()) {
        p.setFont(Scale::font(th.fontCaption, false));
        p.setPen(th.textDim);
        p.drawText(QRect(0, height() - Scale::px(18), width(), Scale::px(18)), Qt::AlignCenter, label_);
        if (!valueText_.isEmpty()) {
            p.setPen(th.accent);
            p.drawText(QRect(0, 0, width(), Scale::px(18)), Qt::AlignCenter, valueText_);
        }
    }
}

void Slider::mousePressEvent(QMouseEvent *e) {
    if (readOnly_) { e->ignore(); return; }
    dragging_ = true;
    int nv = valueFromPos(e->pos());
    if (nv != value_) {
        value_ = nv;
        emit sliderMoved(value_);
        emit valueChanged(value_);
    }
    update();
}

void Slider::mouseMoveEvent(QMouseEvent *e) {
    if (readOnly_ || !dragging_) return;
    int nv = valueFromPos(e->pos());
    if (nv != value_) {
        value_ = nv;
        emit sliderMoved(value_);
        emit valueChanged(value_);
        update();
    }
}

void Slider::mouseReleaseEvent(QMouseEvent *e) {
    if (readOnly_ || !dragging_) return;
    int nv = valueFromPos(e->pos());
    dragging_ = false;
    value_ = nv;
    Vibra::instance().pulse(Vibra::Tap);
    update();
    emit sliderReleased(value_);
    emit valueChanged(value_);
}

void Slider::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                              const QString &prefix) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    QRect r(0, 0, width(), height());
    r.translate(pos());
    hits.append(HitTarget(prefix, r, false));
    if (!label_.isEmpty()) {
        texts.append(TextItem(prefix + QLatin1String(".Lbl"), label_,
                              QRect(0, 0, width(), height()).adjusted(2, 2, -2, -2).translated(pos()),
                              Scale::fontPx(vertical_ ? th.fontCaption : th.fontSub), true));
    }
}

} // namespace cr
