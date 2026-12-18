#include "ui/widgets/TouchList.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "audio/AudioEngine.h"
#include "library/CoverCache.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

namespace cr {

TouchList::TouchList(QWidget *parent)
    : QWidget(parent),
      rowHeightOverride_(0),
      showAlbumCover_(false),
      reorderMode_(false),
      scrollY_(0),
      pressedIdx_(-1),
      pressedPart_(0),
      pressY_(0),
      lastY_(0),
      dragStartScroll_(0),
      dragged_(false),
      velocityY_(0.0f),
      longPressTimer_(new QTimer(this)),
      inertiaTimer_(new QTimer(this)) {
    longPressTimer_->setSingleShot(true);
    longPressTimer_->setInterval(500);
    connect(longPressTimer_, SIGNAL(timeout()), this, SLOT(onLongPress()));

    inertiaTimer_->setInterval(24);
    connect(inertiaTimer_, SIGNAL(timeout()), this, SLOT(onInertiaTick()));
}

void TouchList::setItems(const QVector<TouchListItem> &items) {
    items_ = items;
    pressedIdx_ = -1;
    clampScroll();
    update();
}

void TouchList::setActiveIndex(int activeIdx, bool playing) {
    bool changed = false;
    for (int i = 0; i < items_.size(); ++i) {
        bool act = (i == activeIdx);
        bool ply = act && playing;
        if (items_[i].active != act || items_[i].playing != ply) {
            items_[i].active = act;
            items_[i].playing = ply;
            items_[i].cachedTextW = -1;
            changed = true;
        }
    }
    if (changed) update();
}

void TouchList::setActiveById(const QString &id, bool playing) {
    bool changed = false;
    for (int i = 0; i < items_.size(); ++i) {
        bool act = (!id.isEmpty() && items_[i].id == id);
        bool ply = act && playing;
        if (items_[i].active != act || items_[i].playing != ply) {
            items_[i].active = act;
            items_[i].playing = ply;
            items_[i].cachedTextW = -1;
            changed = true;
        }
    }
    if (changed) update();
}

void TouchList::clear() {
    items_.clear();
    scrollY_ = 0;
    pressedIdx_ = -1;
    update();
}

void TouchList::setReorderMode(bool enabled) {
    reorderMode_ = enabled;
    update();
}

void TouchList::setEmptyText(const QString &text) {
    emptyText_ = text;
    update();
}

void TouchList::setRowHeight(int px) {
    rowHeightOverride_ = px;
    clampScroll();
    update();
}

void TouchList::setShowAlbumCover(bool show) {
    showAlbumCover_ = show;
    update();
}

void TouchList::setScrollY(int y) {
    scrollY_ = y;
    clampScroll();
    update();
}

int TouchList::rowHeightActual() const {
    if (rowHeightOverride_ > 0) return qMax(Scale::minTouchPx(), rowHeightOverride_);
    return Scale::rowHeightPx();
}

int TouchList::maxScroll() const {
    if (items_.isEmpty()) return 0;
    int rh = rowHeightActual();
    int gap = Scale::minGapPx();
    int topPad = Scale::minGapPx();
    int total = topPad * 2 + items_.size() * rh + (items_.size() - 1) * gap;
    return qMax(0, total - height());
}

void TouchList::clampScroll() {
    int mx = maxScroll();
    if (scrollY_ < 0) scrollY_ = 0;
    if (scrollY_ > mx) scrollY_ = mx;
}

QRect TouchList::rowRect(int index) const {
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int rh = rowHeightActual();
    int y = Scale::minGapPx() + index * (rh + gap) - scrollY_;
    return QRect(margin, y, qMax(20, width() - 2 * margin), rh);
}

QRect TouchList::rightBtnRect(const QRect &rr) const {
    int bw = Scale::minTouchPx();
    int pad = Scale::px(4);
    int bh = qMax(Scale::minTouchPx(), rr.height() - 2 * pad);
    if (bh > rr.height()) bh = rr.height();
    return QRect(rr.right() - bw - pad + 1, rr.top() + (rr.height() - bh) / 2, bw, bh);
}

QRect TouchList::moveDownRect(const QRect &rr) const {
    int bw = Scale::minTouchPx();
    int bh = rr.height();
    return QRect(rr.right() - bw + 1, rr.top(), bw, bh);
}

QRect TouchList::moveUpRect(const QRect &rr) const {
    int bw = Scale::minTouchPx();
    int gap = Scale::minGapPx();
    QRect dr = moveDownRect(rr);
    return QRect(dr.left() - gap - bw, rr.top(), bw, rr.height());
}

int TouchList::indexAtY(int y) const {
    int rh = rowHeightActual();
    int gap = Scale::minGapPx();
    int step = rh + gap;
    int rel = y + scrollY_ - Scale::minGapPx();
    if (rel < 0) return -1;
    int idx = rel / step;
    if (idx < 0 || idx >= items_.size()) return -1;
    if ((rel % step) >= rh) return -1;
    return idx;
}

void TouchList::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    clampScroll();
}

void TouchList::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    bool scrolling = dragged_ || inertiaTimer_->isActive();
    p.setRenderHint(QPainter::Antialiasing, (th.style == Settings::Walkman) && !scrolling);

    if (items_.isEmpty()) {
        p.setFont(Scale::font(th.fontList));
        p.setPen(th.textDim);
        p.drawText(rect().adjusted(Scale::edgeMarginPx(), 0, -Scale::edgeMarginPx(), 0),
                   Qt::AlignCenter | Qt::TextWordWrap, emptyText_);
        return;
    }

    int rh = rowHeightActual();
    int gap = Scale::minGapPx();
    int step = rh + gap;
    int first = qMax(0, (scrollY_ - Scale::minGapPx()) / step);
    int last = qMin(items_.size() - 1, (scrollY_ + height()) / step + 1);
    int rad = Scale::px(th.cardRadiusBase);
    bool fastFlick = inertiaTimer_->isActive() && qAbs(velocityY_) > 18.0f;

    QFont tfNorm = Scale::font(th.fontList, false);
    QFont tfAct = Scale::font(th.fontList, true);
    QFont sf = Scale::font(th.fontSub, false);
    QFont bf = Scale::font(th.fontCaption, false);
    QFontMetrics tfmNorm(tfNorm), tfmAct(tfAct), sfm(sf), bfm(bf);
    quint32 fontKey = ((quint32)Scale::fontPx(th.fontList) << 16) ^ (quint32)Scale::fontPx(th.fontSub);

    for (int i = first; i <= last; ++i) {
        QRect rr = rowRect(i);
        const TouchListItem &it = items_[i];

        QColor bg = (i == pressedIdx_ && pressedPart_ == 0) ? th.panelPressed
                  : (it.active ? th.panelAlt : th.panel);
        if (it.accent) {
            p.setPen(QPen(th.accent, qMax(1, Scale::px(2))));
        } else {
            p.setPen(th.border);
        }
        p.setBrush(bg);
        if (rad > 0) p.drawRoundedRect(rr, rad, rad);
        else p.drawRect(rr);

        if (it.active) {
            p.fillRect(QRect(rr.left(), rr.top() + Scale::px(6), Scale::px(4), rr.height() - Scale::px(12)), th.accent);
        }

        int leftX = rr.left() + Scale::px(10);
        if (showAlbumCover_ || !it.icon.isNull()) {
            int covSz = qMin(rr.height() - Scale::px(10), Scale::px(48));
            QRect cr(leftX, rr.top() + (rr.height() - covSz) / 2, covSz, covSz);
            if (!it.icon.isNull()) {
                p.drawPixmap(cr, it.icon);
            } else if (!it.albumKey.isEmpty()) {
                p.drawPixmap(cr, CoverCache::instance().getPixmap(it.albumKey, covSz, !fastFlick));
            } else {
                Icons::draw(&p, Icons::MusicNote, cr, it.active ? th.accent : th.textDim);
            }
            leftX = cr.right() + Scale::px(10);
        }

        int rightLimit = rr.right() - Scale::px(10);
        if (reorderMode_) {
            QRect ur = moveUpRect(rr);
            QRect dr = moveDownRect(rr);
            p.setPen(th.border);
            p.setBrush(th.panelAlt);
            p.drawRect(ur);
            p.drawRect(dr);
            {
                int icSz = qMin(Scale::px(18), qMax(Scale::px(12), ur.height() - Scale::px(12)));
                QRect iu(ur.center().x() - icSz / 2, ur.center().y() - icSz / 2, icSz, icSz);
                QRect id(dr.center().x() - icSz / 2, dr.center().y() - icSz / 2, icSz, icSz);
                Icons::draw(&p, Icons::ArrowUp, iu, i > 0 ? th.text : th.disabled);
                Icons::draw(&p, Icons::ArrowDown, id, i + 1 < items_.size() ? th.text : th.disabled);
            }
            rightLimit = ur.left() - Scale::minGapPx();
        } else if (it.hasRightAction) {
            QRect br = rightBtnRect(rr);
            p.setPen(th.border);
            p.setBrush(th.panelAlt);
            if (rad > 0) p.drawRoundedRect(br, rad, rad);
            else p.drawRect(br);
            if (it.rightActionText.isEmpty()) {
                int icSz = qMin(Scale::px(20), qMax(Scale::px(14), br.height() - Scale::px(10)));
                QRect ir(br.center().x() - icSz / 2, br.center().y() - icSz / 2, icSz, icSz);
                Icons::draw(&p, it.rightActionIcon, ir, th.accent);
            } else {
                p.setFont(sf);
                p.setPen(th.accent);
                p.drawText(br, Qt::AlignCenter, it.rightActionText);
            }
            rightLimit = br.left() - Scale::minGapPx();
        } else if (!it.badge.isEmpty()) {
            const int bfp = Scale::fontPx(th.fontCaption);
            if (it.cachedBadgeW < 0 || it.cachedBadgeFontPx != bfp) {
                it.cachedBadgeW = bfm.width(it.badge);
                it.cachedBadgeFontPx = bfp;
            }
            int bw = qMin(Scale::px(90), it.cachedBadgeW + Scale::px(12));
            QRect br(rightLimit - bw, rr.top(), bw, rr.height());
            p.setFont(bf);
            p.setPen(it.active ? th.accent : th.textDim);
            p.drawText(br, Qt::AlignVCenter | Qt::AlignRight, it.badge);
            rightLimit = br.left() - Scale::px(8);
        }

        if (it.playing) {
            int markSz = qMax(Scale::px(14), Scale::px(18));
            int markW = markSz + Scale::px(4);
            QRect mk(rightLimit - markW, rr.top() + (rr.height() - markSz) / 2, markSz, markSz);
            Icons::draw(&p, Icons::Play, mk, th.accent);
            rightLimit -= markW;
        }

        int textW = qMax(20, rightLimit - leftX);
        const QFont &tf = it.active ? tfAct : tfNorm;
        const QFontMetrics &tfm = it.active ? tfmAct : tfmNorm;
        if (it.cachedTextW != textW || it.cachedFontKey != fontKey) {
            it.cachedElTitle = tfm.elidedText(it.title, Qt::ElideRight, textW);
            it.cachedElSub = it.subtitle.isEmpty() ? QString() : sfm.elidedText(it.subtitle, Qt::ElideRight, textW);
            it.cachedTextW = textW;
            it.cachedFontKey = fontKey;
        }
        p.setFont(tf);
        p.setPen(it.active ? th.accent : th.text);
        if (it.subtitle.isEmpty()) {
            p.drawText(QRect(leftX, rr.top(), textW, rr.height()), Qt::AlignVCenter | Qt::AlignLeft, it.cachedElTitle);
        } else {
            int topH = rr.height() * 54 / 100;
            p.drawText(QRect(leftX, rr.top() + Scale::px(4), textW, topH), Qt::AlignVCenter | Qt::AlignLeft, it.cachedElTitle);

            p.setFont(sf);
            p.setPen(th.textDim);
            p.drawText(QRect(leftX, rr.top() + topH, textW, rr.height() - topH - Scale::px(4)),
                       Qt::AlignVCenter | Qt::AlignLeft, it.cachedElSub);
        }
    }

    // Thin scroll indicator
    int mx = maxScroll();
    if (mx > 0 && height() > 40) {
        int barW = qMax(3, Scale::px(4));
        int thumbH = qMax(Scale::px(24), height() * height() / (height() + mx));
        int thumbY = (height() - thumbH) * scrollY_ / mx;
        p.fillRect(QRect(width() - barW - 1, thumbY, barW, thumbH), th.accent);
    }
}

void TouchList::mousePressEvent(QMouseEvent *e) {
    inertiaTimer_->stop();
    velocityY_ = 0.0f;
    pressY_ = e->y();
    lastY_ = e->y();
    dragStartScroll_ = scrollY_;
    dragged_ = false;
    pressedIdx_ = indexAtY(e->y());
    pressedPart_ = 0;

    if (pressedIdx_ >= 0) {
        QRect rr = rowRect(pressedIdx_);
        if (reorderMode_) {
            if (moveUpRect(rr).contains(e->pos())) pressedPart_ = 2;
            else if (moveDownRect(rr).contains(e->pos())) pressedPart_ = 3;
        } else if (items_[pressedIdx_].hasRightAction && rightBtnRect(rr).contains(e->pos())) {
            pressedPart_ = 1;
        }
        if (pressedPart_ == 0) {
            longPressTimer_->start();
        }
    }
    update();
}

void TouchList::mouseMoveEvent(QMouseEvent *e) {
    if (pressedIdx_ < 0 && !dragged_) {
        // Allow scrolling even if press started in gap
    }
    int dy = e->y() - pressY_;
    int thresh = qMax(8, Scale::px(12));
    if (!dragged_ && qAbs(dy) > thresh) {
        dragged_ = true;
        longPressTimer_->stop();
        pressedIdx_ = -1;
    }
    if (dragged_) {
        velocityY_ = (float)(lastY_ - e->y());
        scrollY_ = dragStartScroll_ - dy;
        clampScroll();
        update();
    }
    lastY_ = e->y();
}

void TouchList::mouseReleaseEvent(QMouseEvent *e) {
    longPressTimer_->stop();
    if (dragged_) {
        dragged_ = false;
        if (qAbs(velocityY_) > 2.5f && maxScroll() > 0) {
            inertiaTimer_->start();
        }
        pressedIdx_ = -1;
        update();
        return;
    }

    int idx = indexAtY(e->y());
    int actIdx = pressedIdx_;
    int part = pressedPart_;
    pressedIdx_ = -1;
    update();

    if (actIdx >= 0 && actIdx == idx && actIdx < items_.size()) {
        if (part == 2) {
            if (actIdx > 0) {
                Vibra::instance().pulse(Vibra::Tap);
                emit itemMoveRequested(actIdx, actIdx - 1);
            }
        } else if (part == 3) {
            if (actIdx + 1 < items_.size()) {
                Vibra::instance().pulse(Vibra::Tap);
                emit itemMoveRequested(actIdx, actIdx + 1);
            }
        } else if (part == 1) {
            Vibra::instance().pulse(Vibra::Tap);
            emit itemRightActionClicked(actIdx);
        } else {
            Vibra::instance().pulse(Vibra::Tap);
            emit itemActivated(actIdx);
        }
    }
}

void TouchList::wheelEvent(QWheelEvent *e) {
    scrollY_ -= e->delta() / 2;
    clampScroll();
    update();
    e->accept();
}

void TouchList::onLongPress() {
    if (!dragged_ && pressedIdx_ >= 0 && pressedIdx_ < items_.size()) {
        int idx = pressedIdx_;
        pressedIdx_ = -1;
        Vibra::instance().pulse(Vibra::LongPress);
        update();
        emit itemLongPressed(idx);
    }
}

void TouchList::hideEvent(QHideEvent *e) {
    inertiaTimer_->stop();
    longPressTimer_->stop();
    dragged_ = false;
    pressedIdx_ = -1;
    QWidget::hideEvent(e);
}

void TouchList::onInertiaTick() {
    if (AudioEngine::audioStarved()) return;
    scrollY_ += qRound(velocityY_);
    velocityY_ *= 0.88f;
    clampScroll();
    update();
    if (qAbs(velocityY_) < 0.8f || scrollY_ == 0 || scrollY_ == maxScroll()) {
        inertiaTimer_->stop();
        update();
    }
}

void TouchList::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts,
                                 const QString &prefix) const {
    if (!Page::isLintEnabled() || !isVisible() || items_.isEmpty()) return;
    Theme th = Theme::current();
    QPoint off = pos();
    int rh = rowHeightActual();
    int gap = Scale::minGapPx();
    int step = rh + gap;
    int first = qMax(0, (scrollY_ - Scale::minGapPx()) / step);
    int last = qMin(items_.size() - 1, (scrollY_ + height()) / step + 1);

    for (int i = first; i <= last; ++i) {
        QRect rr = rowRect(i);
        // Only lint rows completely inside the visible viewport to avoid false edge-clipping alerts
        if (rr.top() < 0 || rr.bottom() > height() - 1) continue;
        if (reorderMode_) {
            QRect ur = moveUpRect(rr);
            QRect dr = moveDownRect(rr);
            QRect mainR(rr.left(), rr.top(), ur.left() - Scale::minGapPx() - rr.left(), rr.height());
            hits.append(HitTarget(QString::fromLatin1("%1.Row.%2").arg(prefix).arg(i), mainR.translated(off), false));
            hits.append(HitTarget(QString::fromLatin1("%1.Up.%2").arg(prefix).arg(i), ur.translated(off), false));
            hits.append(HitTarget(QString::fromLatin1("%1.Down.%2").arg(prefix).arg(i), dr.translated(off), false));
        } else if (items_[i].hasRightAction) {
            QRect br = rightBtnRect(rr);
            QRect mainR(rr.left(), rr.top(), br.left() - Scale::minGapPx() - rr.left(), rr.height());
            hits.append(HitTarget(QString::fromLatin1("%1.Row.%2").arg(prefix).arg(i), mainR.translated(off), false));
            hits.append(HitTarget(QString::fromLatin1("%1.Btn.%2").arg(prefix).arg(i), br.translated(off), false));
        } else {
            hits.append(HitTarget(QString::fromLatin1("%1.Row.%2").arg(prefix).arg(i), rr.translated(off), false));
        }
        texts.append(TextItem(QString::fromLatin1("%1.Txt.%2").arg(prefix).arg(i), items_[i].title,
                              rr.adjusted(Scale::px(8), Scale::px(2), -Scale::px(8), -Scale::px(2)).translated(off),
                              Scale::fontPx(th.fontList), true));
    }
}

} // namespace cr
