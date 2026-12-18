#include "ui/widgets/Switch.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

Switch::Switch(QWidget *parent)
    : QWidget(parent), checked_(false), pressed_(false) {}

void Switch::setText(const QString &title, const QString &subtitle) {
    title_ = title;
    subtitle_ = subtitle;
    update();
}

void Switch::setChecked(bool checked) {
    if (checked_ != checked) {
        checked_ = checked;
        update();
    }
}

int Switch::preferredHeight() const {
    return subtitle_.isEmpty() ? Scale::minTouchPx() : Scale::rowHeightPx();
}

void Switch::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    int rad = Scale::px(th.cardRadiusBase);
    p.setPen(th.border);
    p.setBrush(pressed_ ? th.panelPressed : th.panel);
    if (rad > 0) p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), rad, rad);
    else p.drawRect(rect().adjusted(0, 0, -1, -1));

    int swW = Scale::px(54);
    int swH = Scale::px(28);
    int pad = Scale::px(12);
    QRect swRect(width() - pad - swW, (height() - swH) / 2, swW, swH);

    p.setPen(checked_ ? th.accent : th.border);
    p.setBrush(checked_ ? th.accent : th.panelAlt);
    int sRad = (th.style == Settings::Walkman) ? swH / 2 : 2;
    p.drawRoundedRect(swRect, sRad, sRad);

    int knobSz = swH - Scale::px(6);
    int kx = checked_ ? (swRect.right() - knobSz - Scale::px(3)) : (swRect.left() + Scale::px(3));
    QRect knob(kx, swRect.top() + Scale::px(3), knobSz, knobSz);
    p.setPen(Qt::NoPen);
    p.setBrush(checked_ ? th.accentText : th.text);
    p.drawRoundedRect(knob, sRad, sRad);

    int textW = qMax(20, swRect.left() - pad - Scale::px(8));
    QRect tr(pad, 0, textW, height());
    QFont tf = Scale::font(th.fontList, false);
    QFontMetrics fm(tf);
    p.setFont(tf);
    p.setPen(th.text);
    if (subtitle_.isEmpty()) {
        p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, fm.elidedText(title_, Qt::ElideRight, textW));
    } else {
        int h1 = height() * 54 / 100;
        p.drawText(QRect(pad, Scale::px(4), textW, h1), Qt::AlignVCenter | Qt::AlignLeft,
                   fm.elidedText(title_, Qt::ElideRight, textW));
        QFont sf = Scale::font(th.fontSub, false);
        QFontMetrics sfm(sf);
        p.setFont(sf);
        p.setPen(th.textDim);
        p.drawText(QRect(pad, h1, textW, height() - h1 - Scale::px(4)), Qt::AlignVCenter | Qt::AlignLeft,
                   sfm.elidedText(subtitle_, Qt::ElideRight, textW));
    }
}

void Switch::mousePressEvent(QMouseEvent *) {
    pressed_ = true;
    update();
}

void Switch::mouseReleaseEvent(QMouseEvent *e) {
    pressed_ = false;
    if (rect().contains(e->pos())) {
        checked_ = !checked_;
        Vibra::instance().pulse(Vibra::Toggle);
        update();
        emit toggled(checked_);
    } else {
        update();
    }
}

void Switch::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                              const QString &prefix) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    QRect r = rect().translated(pos());
    hits.append(HitTarget(prefix, r, false));
    texts.append(TextItem(prefix + QLatin1String(".Txt"), title_,
                          r.adjusted(4, 2, -4, -2), Scale::fontPx(th.fontList), true));
}

} // namespace cr
