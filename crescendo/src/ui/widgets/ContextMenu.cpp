#include "ui/widgets/ContextMenu.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

ContextMenu::ContextMenu(QWidget *parent)
    : QWidget(parent), expanded_(false), pressed_(-1) {
    hide();
}

void ContextMenu::open(const QString &title, const QVector<ContextAction> &actions) {
    title_ = title;
    actions_ = actions;
    expanded_ = false;
    pressed_ = -1;
    if (parentWidget()) setGeometry(0, 0, parentWidget()->width(), parentWidget()->height());
    relayout();
    show();
    raise();
    update();
}

void ContextMenu::closeMenu() {
    pressed_ = -1;
    hide();
}

QVector<ContextAction> ContextMenu::visibleActions() const {
    if (expanded_ || actions_.size() <= 7) return actions_;
    return actions_;
}

void ContextMenu::relayout() {
    itemRects_.clear();
    itemMap_.clear();
    if (width() <= 0 || height() <= 0) return;

    int margin = Scale::edgeMarginPx() + Scale::px(6);
    int gap = Scale::minGapPx();
    int minH = Scale::minTouchPx();

    // Limit displayed rows before "More"
    QVector<int> dispIdx;
    bool hasOverflow = (!expanded_ && actions_.size() > 7);
    if (hasOverflow) {
        for (int i = 0; i < 6; ++i) dispIdx.append(i);
        dispIdx.append(-1); // "More"
    } else {
        for (int i = 0; i < actions_.size(); ++i) dispIdx.append(i);
    }

    int cardW = qMin(width() - 2 * margin, Scale::isLandscape() ? Scale::px(540) : Scale::px(330));
    bool twoCol = (height() < Scale::px(440) && dispIdx.size() >= 4);
    int cols = twoCol ? 2 : 1;
    int rows = (dispIdx.size() + cols - 1) / cols;

    int titleH = Scale::px(36);
    int pad = Scale::px(12);
    int innerW = cardW - 2 * pad;
    int itemW = (innerW - (cols - 1) * gap) / cols;
    int itemH = minH;

    int cardH = pad + titleH + gap + rows * itemH + qMax(0, rows - 1) * gap + pad;
    while (cardH > height() - 2 * margin && rows > 1 && itemH > Scale::minTouchPx()) {
        --itemH;
        cardH = pad + titleH + gap + rows * itemH + qMax(0, rows - 1) * gap + pad;
    }

    int cx = (width() - cardW) / 2;
    int cy = qMax(margin, (height() - cardH) / 2);
    cardRect_ = QRect(cx, cy, cardW, cardH);
    titleRect_ = QRect(cx + pad, cy + pad, innerW, titleH);

    int startY = titleRect_.bottom() + gap + 1;
    for (int i = 0; i < dispIdx.size(); ++i) {
        int r = i / cols;
        int c = i % cols;
        int ix = cx + pad + c * (itemW + gap);
        int iy = startY + r * (itemH + gap);
        itemRects_.append(QRect(ix, iy, itemW, itemH));
        itemMap_.append(dispIdx[i]);
    }
}

void ContextMenu::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    relayout();
}

void ContextMenu::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    p.fillRect(rect(), QColor(0, 0, 0, 165));

    int rad = Scale::px(th.cardRadiusBase);
    p.setPen(QPen(th.accent, qMax(1, Scale::px(2))));
    p.setBrush(th.panel);
    if (rad > 0) p.drawRoundedRect(cardRect_, rad, rad);
    else p.drawRect(cardRect_);

    QFont tf = Scale::font(th.fontTitle, true);
    QFontMetrics tfm(tf);
    p.setFont(tf);
    p.setPen(th.text);
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignLeft,
               tfm.elidedText(title_, Qt::ElideRight, titleRect_.width()));

    p.setPen(th.border);
    p.drawLine(titleRect_.left(), titleRect_.bottom(), titleRect_.right(), titleRect_.bottom());

    QFont f = Scale::font(th.fontList, false);
    QFontMetrics fm(f);
    for (int i = 0; i < itemRects_.size(); ++i) {
        const QRect &r = itemRects_[i];
        int mapIdx = itemMap_[i];
        bool isMore = (mapIdx < 0);
        bool dest = (!isMore && actions_[mapIdx].destructive);
        QString lbl = isMore ? trStr(Strings::More) : actions_[mapIdx].text;
        Icons::Id ic = isMore ? Icons::More : actions_[mapIdx].icon;

        p.setPen(th.border);
        p.setBrush(i == pressed_ ? th.panelPressed : th.panelAlt);
        if (rad > 0) p.drawRoundedRect(r, rad, rad);
        else p.drawRect(r);

        int icSz = qMin(r.height() - Scale::px(14), Scale::px(22));
        QRect icR(r.left() + Scale::px(10), r.top() + (r.height() - icSz) / 2, icSz, icSz);
        QColor fg = dest ? th.danger : th.text;
        Icons::draw(&p, ic, icR, dest ? th.danger : th.accent);

        int tx = icR.right() + Scale::px(10);
        int tw = qMax(20, r.right() - Scale::px(8) - tx);
        p.setFont(f);
        p.setPen(fg);
        p.drawText(QRect(tx, r.top(), tw, r.height()), Qt::AlignVCenter | Qt::AlignLeft,
                   fm.elidedText(lbl, Qt::ElideRight, tw));
    }
}

void ContextMenu::mousePressEvent(QMouseEvent *e) {
    pressed_ = -1;
    for (int i = 0; i < itemRects_.size(); ++i) {
        if (itemRects_[i].contains(e->pos())) { pressed_ = i; break; }
    }
    update();
}

void ContextMenu::mouseReleaseEvent(QMouseEvent *e) {
    int pIdx = pressed_;
    pressed_ = -1;
    if (!cardRect_.contains(e->pos())) {
        closeMenu();
        emit dismissed();
        return;
    }
    update();
    if (pIdx >= 0 && pIdx < itemRects_.size() && itemRects_[pIdx].contains(e->pos())) {
        int mapIdx = itemMap_[pIdx];
        Vibra::instance().pulse(Vibra::Tap);
        if (mapIdx < 0) {
            expanded_ = true;
            relayout();
            update();
        } else {
            int actId = actions_[mapIdx].id;
            closeMenu();
            emit actionTriggered(actId);
        }
    }
}

void ContextMenu::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    texts.append(TextItem(QLatin1String("ContextMenu.Title"), title_, titleRect_, Scale::fontPx(th.fontTitle), true));
    for (int i = 0; i < itemRects_.size(); ++i) {
        int mapIdx = itemMap_[i];
        QString lbl = (mapIdx < 0) ? trStr(Strings::More) : actions_[mapIdx].text;
        hits.append(HitTarget(QString::fromLatin1("ContextMenu.Item.%1").arg(i), itemRects_[i], false));
        texts.append(TextItem(QString::fromLatin1("ContextMenu.Txt.%1").arg(i), lbl,
                              itemRects_[i].adjusted(4, 2, -4, -2), Scale::fontPx(th.fontList), true));
    }
}

} // namespace cr
