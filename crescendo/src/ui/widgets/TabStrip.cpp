#include "ui/widgets/TabStrip.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

TabStrip::TabStrip(QWidget *parent)
    : QWidget(parent), current_(0), pressed_(-1) {}

void TabStrip::setTabs(const QStringList &tabs) {
    tabs_ = tabs;
    if (current_ >= tabs_.size()) current_ = 0;
    updateRects();
    update();
}

void TabStrip::setCurrentIndex(int index) {
    if (index < 0 || index >= tabs_.size()) return;
    current_ = index;
    update();
}

int TabStrip::preferredHeight() const {
    return Scale::minTouchPx();
}

void TabStrip::updateRects() {
    rects_.clear();
    if (tabs_.isEmpty()) return;
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int n = tabs_.size();
    int avail = qMax(40, width() - 2 * margin - (n - 1) * gap);
    int each = avail / n;
    int x = margin;
    for (int i = 0; i < n; ++i) {
        int tw = (i == n - 1) ? (width() - margin - x) : each;
        rects_.append(QRect(x, 0, qMax(Scale::minTouchPx(), tw), qMax(Scale::minTouchPx(), height())));
        x += tw + gap;
    }
}

void TabStrip::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    updateRects();
}

void TabStrip::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    p.fillRect(rect(), th.panelAlt);
    p.setPen(th.border);
    p.drawLine(0, height() - 1, width(), height() - 1);

    QFont f = Scale::font(th.fontSub, false);
    QFont fb = Scale::font(th.fontSub, true);
    int rad = Scale::px(th.radiusBase);

    for (int i = 0; i < tabs_.size() && i < rects_.size(); ++i) {
        const QRect &r = rects_[i];
        bool act = (i == current_);
        bool prs = (i == pressed_);
        if (prs) {
            p.setBrush(th.panelPressed);
            p.setPen(Qt::NoPen);
            if (rad > 0) p.drawRoundedRect(r.adjusted(0, 2, 0, -2), rad, rad);
            else p.drawRect(r.adjusted(0, 2, 0, -2));
        } else if (act) {
            p.fillRect(QRect(r.left(), r.bottom() - Scale::px(3), r.width(), Scale::px(3)), th.accent);
        }
        p.setFont(act ? fb : f);
        p.setPen(act ? th.accent : th.textDim);
        QFontMetrics fm(act ? fb : f);
        p.drawText(r.adjusted(2, 0, -2, 0), Qt::AlignCenter,
                   fm.elidedText(tabs_[i], Qt::ElideRight, qMax(10, r.width() - 4)));
    }
}

void TabStrip::mousePressEvent(QMouseEvent *e) {
    pressed_ = -1;
    for (int i = 0; i < rects_.size(); ++i) {
        if (rects_[i].contains(e->pos())) { pressed_ = i; break; }
    }
    update();
}

void TabStrip::mouseReleaseEvent(QMouseEvent *e) {
    int pIdx = pressed_;
    pressed_ = -1;
    update();
    if (pIdx >= 0 && pIdx < rects_.size() && rects_[pIdx].contains(e->pos())) {
        current_ = pIdx;
        Vibra::instance().pulse(Vibra::Tap);
        update();
        emit tabSelected(pIdx);
    }
}

void TabStrip::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                                const QString &prefix) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    QPoint off = pos();
    for (int i = 0; i < tabs_.size() && i < rects_.size(); ++i) {
        QRect r = rects_[i].translated(off);
        hits.append(HitTarget(QString::fromLatin1("%1.%2").arg(prefix).arg(i), r, false));
        texts.append(TextItem(QString::fromLatin1("%1.Txt.%2").arg(prefix).arg(i), tabs_[i],
                              r.adjusted(2, 2, -2, -2), Scale::fontPx(th.fontSub), true));
    }
}

} // namespace cr
