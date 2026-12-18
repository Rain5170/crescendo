#include "ui/widgets/Chips.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "platform/Vibra.h"
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>

namespace cr {

Chips::Chips(QWidget *parent)
    : QWidget(parent), selected_(0), pressed_(-1) {}

void Chips::setOptions(const QStringList &options) {
    options_ = options;
    if (selected_ >= options_.size()) selected_ = 0;
    int th = 0;
    layoutChips(width() > 0 ? width() : 320, rects_, th);
    update();
}

void Chips::setTitle(const QString &title, const QString &detail) {
    title_ = title;
    detail_ = detail;
    update();
}

// Height of the optional title/detail header (0 when no title is set).
int Chips::headerHeight() const {
    if (title_.isEmpty()) return 0;
    Theme th = Theme::current();
    int h = QFontMetrics(Scale::font(th.fontList, true)).height();
    if (!detail_.isEmpty()) {
        h += Scale::px(2) + QFontMetrics(Scale::font(th.fontSub, false)).height();
    }
    h += Scale::px(6);
    return h;
}

void Chips::setSelectedIndex(int idx) {
    if (idx < 0 || idx >= options_.size()) return;
    selected_ = idx;
    update();
}

void Chips::layoutChips(int w, QVector<QRect> &out, int &totalH) const {
    out.clear();
    Theme th = Theme::current();
    QFontMetrics fm(Scale::font(th.fontSub, false));
    int gap = Scale::minGapPx();
    int minH = Scale::minTouchPx();
    int padX = Scale::px(14);
    int x = 0;
    int y = 0;

    for (int i = 0; i < options_.size(); ++i) {
        int cw = qMax(minH, fm.width(options_[i]) + padX * 2);
        if (cw > w) cw = w;
        if (x > 0 && x + cw > w) {
            x = 0;
            y += minH + gap;
        }
        out.append(QRect(x, y, cw, minH));
        x += cw + gap;
    }
    totalH = options_.isEmpty() ? minH : (y + minH);
}

int Chips::preferredHeightForWidth(int w) const {
    QVector<QRect> tmp;
    int h = 0;
    layoutChips(w, tmp, h);
    return h + headerHeight();
}

void Chips::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    int h = 0;
    layoutChips(width(), rects_, h);
    const int off = headerHeight();
    for (int i = 0; i < rects_.size(); ++i) rects_[i].translate(0, off);
}

void Chips::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    int rad = (th.style == Settings::Walkman) ? Scale::px(14) : 0;
    QFont f = Scale::font(th.fontSub, false);
    QFont fb = Scale::font(th.fontSub, true);

    // Header: bold title + dimmed single-line description.
    if (!title_.isEmpty()) {
        int y = 0;
        QFont tf = Scale::font(th.fontList, true);
        QFontMetrics tfm(tf);
        p.setFont(tf);
        p.setPen(th.text);
        p.drawText(QRect(0, y, width(), tfm.height()), Qt::AlignVCenter | Qt::AlignLeft,
                   tfm.elidedText(title_, Qt::ElideRight, width()));
        y += tfm.height() + Scale::px(2);
        if (!detail_.isEmpty()) {
            QFont df = Scale::font(th.fontSub, false);
            QFontMetrics dfm(df);
            p.setFont(df);
            p.setPen(th.textDim);
            p.drawText(QRect(0, y, width(), dfm.height()), Qt::AlignVCenter | Qt::AlignLeft,
                       dfm.elidedText(detail_, Qt::ElideRight, width()));
        }
    }

    for (int i = 0; i < options_.size() && i < rects_.size(); ++i) {
        const QRect &r = rects_[i];
        bool act = (i == selected_);
        bool prs = (i == pressed_);
        p.setPen(act ? th.accent : th.border);
        p.setBrush(prs ? th.panelPressed : (act ? th.accent : th.panel));
        if (rad > 0) p.drawRoundedRect(r.adjusted(0, 0, -1, -1), rad, rad);
        else p.drawRect(r.adjusted(0, 0, -1, -1));

        p.setFont(act ? fb : f);
        p.setPen(act ? th.accentText : th.text);
        p.drawText(r.adjusted(4, 0, -4, 0), Qt::AlignCenter, options_[i]);
    }
}

void Chips::mousePressEvent(QMouseEvent *e) {
    pressed_ = -1;
    for (int i = 0; i < rects_.size(); ++i) {
        if (rects_[i].contains(e->pos())) { pressed_ = i; break; }
    }
    update();
}

void Chips::mouseReleaseEvent(QMouseEvent *e) {
    int idx = pressed_;
    pressed_ = -1;
    update();
    if (idx >= 0 && idx < rects_.size() && rects_[idx].contains(e->pos())) {
        selected_ = idx;
        Vibra::instance().pulse(Vibra::Tap);
        update();
        emit selectedChanged(idx);
    }
}

void Chips::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                             const QString &prefix) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    QPoint off = pos();
    if (!title_.isEmpty()) {
        int y = 0;
        QFont tf = Scale::font(th.fontList, true);
        int tfh = QFontMetrics(tf).height();
        texts.append(TextItem(prefix + QLatin1String(".Title"), title_,
                              QRect(off.x(), off.y() + y, width(), tfh), Scale::fontPx(th.fontList), true));
        y += tfh + Scale::px(2);
        if (!detail_.isEmpty()) {
            texts.append(TextItem(prefix + QLatin1String(".Detail"), detail_,
                                  QRect(off.x(), off.y() + y, width(), QFontMetrics(Scale::font(th.fontSub, false)).height()),
                                  Scale::fontPx(th.fontSub), true));
        }
    }
    for (int i = 0; i < options_.size() && i < rects_.size(); ++i) {
        QRect r = rects_[i].translated(off);
        hits.append(HitTarget(QString::fromLatin1("%1.%2").arg(prefix).arg(i), r, false));
        texts.append(TextItem(QString::fromLatin1("%1.Txt.%2").arg(prefix).arg(i), options_[i],
                              r.adjusted(2, 2, -2, -2), Scale::fontPx(th.fontSub), true));
    }
}

} // namespace cr
