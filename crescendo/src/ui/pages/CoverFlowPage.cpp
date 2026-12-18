#include "ui/pages/CoverFlowPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "library/CoverCache.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>
#include <math.h>

namespace cr {

namespace {

QFont mkFont(int px, bool bold) {
    QFont f;
#ifndef __SYMBIAN32__
    f.setFamily(QLatin1String("Microsoft YaHei"));
#endif
    f.setPixelSize(qMax(8, px));
    f.setBold(bold);
    return f;
}

// Split a text into at most two lines that fit a w. Never cuts inside a
// character, and only the tail of the second line is elided if it still does
// not fit. CJK text has no spaces, so this is width based rather than word
// based.
void splitTwoLines(const QFontMetrics &fm, const QString &text, int w,
                   QString *line1, QString *line2, bool *usedElide) {
    *line1 = text;
    line2->clear();
    *usedElide = false;
    if (w <= 0) { *line1 = QString(); return; }
    if (fm.width(text) <= w) return;

    int cut = 0;
    int acc = 0;
    while (cut < text.length()) {
        int cw = fm.width(text.at(cut));
        if (acc + cw > w) break;
        acc += cw;
        ++cut;
    }
    if (cut < 1) cut = 1;
    *line1 = text.left(cut);
    QString rest = text.mid(cut);
    if (rest.isEmpty()) return;
    if (fm.width(rest) <= w) {
        *line2 = rest;
    } else {
        *line2 = fm.elidedText(rest, Qt::ElideRight, w);
        *usedElide = true;
    }
}

} // namespace

CoverFlowPage::CoverFlowPage(LibraryIndex *lib, QWidget *parent)
    : Page(parent),
      lib_(lib),
      floatIdx_(0.0f),
      targetIdx_(0),
      velocity_(0.0f),
      dragging_(false),
      pressX_(0),
      lastX_(0),
      dragStartIdx_(0.0f),
      animTimer_(new QTimer(this)),
      pressedBtn_(0) {
    animTimer_->setInterval(24);
    connect(animTimer_, SIGNAL(timeout()), this, SLOT(onAnimTick()));
    if (lib_) connect(lib_, SIGNAL(libraryChanged()), this, SLOT(refreshAlbums()));
    refreshAlbums();
}

QString CoverFlowPage::breadcrumb() const {
    return trStr(Strings::NavHome) + QString::fromUtf8(" > ") + trStr(Strings::NavCoverFlow);
}

void CoverFlowPage::onShown() {
    refreshAlbums();
}

void CoverFlowPage::refreshAlbums() {
    if (!lib_) return;
    albums_ = lib_->albums();
    if (targetIdx_ >= albums_.size()) targetIdx_ = qMax(0, albums_.size() - 1);
    floatIdx_ = (float)targetIdx_;
    relayout();
}

void CoverFlowPage::relayout() {
    clearLintItems();
    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int btnH = Scale::minTouchPx();

    int btnY = height() - margin - btnH;
    int innerW = qMax(40, width() - 2 * margin);
    int bw = qMax(btnH, (innerW - 2 * gap) / 3);
    btnPrev_ = QRect(margin, btnY, bw, btnH);
    btnOpen_ = QRect(btnPrev_.right() + gap, btnY, bw, btnH);
    btnNext_ = QRect(btnOpen_.right() + gap, btnY, width() - margin - (btnOpen_.right() + gap), btnH);

    // Taller info strip: the title may wrap to two lines (spec 15.3, plan A)
    // while the artist keeps a fixed single-line strip underneath.
    int tH = Scale::px(56);
    titleRect_ = QRect(margin, btnY - gap - tH, innerW, tH);
    carouselRect_ = QRect(margin, margin, innerW, qMax(60, titleRect_.top() - gap - margin));

    addHitTarget(QLatin1String("CF.Carousel"), carouselRect_, false);
    addHitTarget(QLatin1String("CF.Prev"), btnPrev_, false);
    addHitTarget(QLatin1String("CF.Open"), btnOpen_, false);
    addHitTarget(QLatin1String("CF.Next"), btnNext_, false);

    QString curTitle = albums_.isEmpty() ? trStr(Strings::EmptyLibrary) : albums_[qBound(0, targetIdx_, albums_.size() - 1)].album;
    addTextItem(QLatin1String("CF.Title"), curTitle, titleRect_, Scale::fontPx(th.fontTitle), true);
    infoPix_ = QPixmap();
    infoKey_.clear();
    update();
}

void CoverFlowPage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    int rad = Scale::px(th.cardRadiusBase);

    if (albums_.isEmpty()) {
        p.setFont(Scale::font(th.fontList, false));
        p.setPen(th.textDim);
        p.drawText(carouselRect_, Qt::AlignCenter | Qt::TextWordWrap, trStr(Strings::EmptyLibrary));
    } else {
        int centerIdx = qRound(floatIdx_);
        centerIdx = qBound(0, centerIdx, albums_.size() - 1);
        int maxSide = 3; // at most 7 visible covers total
        int baseSz = qMin(carouselRect_.height() - Scale::px(12), Scale::px(180));
        if (baseSz < 64) baseSz = 64;
        int cx = carouselRect_.center().x();
        int cy = carouselRect_.center().y();

        // Draw outer items first so center cover sits on top
        for (int pass = maxSide; pass >= 0; --pass) {
            for (int side = -1; side <= 1; side += 2) {
                if (pass == 0 && side > 0) continue;
                int idx = centerIdx + side * pass;
                if (idx < 0 || idx >= albums_.size()) continue;
                float d = (float)idx - floatIdx_;
                float ad = fabs(d);
                if (ad > 3.4f) continue;

                float sc = 1.0f - qMin(0.45f, ad * 0.16f);
                int cw = qRound((float)baseSz * sc * (ad > 0.35f ? 0.82f : 1.0f));
                int ch = qRound((float)baseSz * sc);
                int ox = qRound(d * (float)baseSz * 0.62f);
                QRect r(cx + ox - cw / 2, cy - ch / 2, cw, ch);
                if (r.right() < carouselRect_.left() || r.left() > carouselRect_.right()) continue;

                QPixmap pm = CoverCache::instance().getPixmap(albums_[idx].albumKey, 120);
                p.drawPixmap(r, pm);
                p.setPen(QPen(pass == 0 ? th.accent : th.border, pass == 0 ? Scale::px(2) : 1));
                p.setBrush(Qt::NoBrush);
                p.drawRect(r);
            }
        }

        const AlbumGroup &ag = albums_[centerIdx];
        QString key = ag.albumKey + QLatin1Char('|') + QString::number(titleRect_.width()) +
                      QLatin1Char('|') + QString::number(titleRect_.height()) +
                      QLatin1Char('|') + QString::number(th.text.rgb());
        if (infoPix_.isNull() || infoKey_ != key) {
            infoKey_ = key;
            const int W = qMax(1, titleRect_.width());
            const int H = qMax(1, titleRect_.height());
            const int artistH = qMax(Scale::px(14), H / 4);
            const int titleH = H - artistH;

            infoPix_ = QPixmap(W, H);
            infoPix_.fill(Qt::transparent);
            QPainter ip(&infoPix_);

            // Title first: it owns the width, the artist never squeezes it.
            QFont fBig = mkFont(Scale::fontPx(th.fontTitle), true);
            QFont fSmall = mkFont((Scale::fontPx(th.fontTitle) * 3) / 4, true);
            QString l1, l2;
            bool elided = false;
            splitTwoLines(QFontMetrics(fBig), ag.album, W, &l1, &l2, &elided);
            QFont useFont = fBig;
            if (elided) {
                // One size step down, then accept an ellipsis on line two.
                splitTwoLines(QFontMetrics(fSmall), ag.album, W, &l1, &l2, &elided);
                useFont = fSmall;
            }
            ip.setFont(useFont);
            ip.setPen(th.text);
            if (l2.isEmpty()) {
                ip.drawText(QRect(0, 0, W, titleH), Qt::AlignCenter, l1);
            } else {
                int half = titleH / 2;
                ip.drawText(QRect(0, 0, W, half), Qt::AlignCenter, l1);
                ip.drawText(QRect(0, half, W, titleH - half), Qt::AlignCenter, l2);
            }

            ip.setFont(Scale::font(th.fontSub, false));
            ip.setPen(th.textDim);
            ip.drawText(QRect(0, titleH, W, artistH), Qt::AlignCenter,
                        QFontMetrics(Scale::font(th.fontSub, false)).elidedText(ag.artist, Qt::ElideRight, W));
        }
        p.drawPixmap(titleRect_.topLeft(), infoPix_);
    }

    // Spec 15.4: the two side buttons used to be drawn as U+25C0 / U+25B6 text
    // glyphs, which the S60 system font does not contain - that is why they
    // showed up as empty boxes. They are now proper vector icons from the
    // shared icon set (cached in QPixmapCache, so no per-frame cost), with
    // pressed and disabled states.
    QRect rs[3] = { btnPrev_, btnOpen_, btnNext_ };
    bool prim[3] = { false, true, false };
    bool enabled[3] = { targetIdx_ > 0, true, targetIdx_ < albums_.size() - 1 };

    p.setFont(Scale::font(th.fontSub, true));
    for (int i = 0; i < 3; ++i) {
        QColor edge = prim[i] ? th.accent : th.border;
        QColor fill = (pressedBtn_ == (i + 1)) ? th.panelPressed : (prim[i] ? th.accent : th.panel);
        QColor fg = prim[i] ? th.accentText : th.text;
        if (!enabled[i]) {
            edge = th.border;
            fill = th.panel;
            fg = th.disabled;
        }
        p.setPen(edge);
        p.setBrush(fill);
        if (rad > 0) p.drawRoundedRect(rs[i], rad, rad);
        else p.drawRect(rs[i]);

        QRect inner = rs[i].adjusted(Scale::px(9), Scale::px(9), -Scale::px(9), -Scale::px(9));
        if (i == 0) {
            Icons::draw(&p, Icons::Prev, inner, fg);
        } else if (i == 2) {
            Icons::draw(&p, Icons::Next, inner, fg);
        } else {
            p.setPen(fg);
            p.drawText(rs[i], Qt::AlignCenter, trStr(Strings::PlayAlbum));
        }
    }
}

void CoverFlowPage::mousePressEvent(QMouseEvent *e) {
    animTimer_->stop();
    pressedBtn_ = 0;
    if (btnPrev_.contains(e->pos())) pressedBtn_ = 1;
    else if (btnOpen_.contains(e->pos())) pressedBtn_ = 2;
    else if (btnNext_.contains(e->pos())) pressedBtn_ = 3;
    else if (carouselRect_.contains(e->pos())) {
        dragging_ = true;
        pressX_ = e->x();
        lastX_ = e->x();
        dragStartIdx_ = floatIdx_;
        velocity_ = 0.0f;
    }
    update();
}

void CoverFlowPage::mouseMoveEvent(QMouseEvent *e) {
    if (!dragging_ || albums_.isEmpty()) return;
    int dx = e->x() - pressX_;
    float stepPx = (float)qMax(60, Scale::px(110));
    velocity_ = (float)(lastX_ - e->x()) / stepPx;
    floatIdx_ = qBound(0.0f, dragStartIdx_ - (float)dx / stepPx, (float)(albums_.size() - 1));
    lastX_ = e->x();
    update();
}

void CoverFlowPage::mouseReleaseEvent(QMouseEvent *e) {
    int pb = pressedBtn_;
    pressedBtn_ = 0;
    if (dragging_) {
        dragging_ = false;
        int dx = qAbs(e->x() - pressX_);
        if (dx < Scale::px(12) && !albums_.isEmpty()) {
            // Tap on center vs side cover
            int cx = carouselRect_.center().x();
            int offX = e->x() - cx;
            if (qAbs(offX) < Scale::px(60)) {
                int idx = qBound(0, qRound(floatIdx_), albums_.size() - 1);
                Vibra::instance().pulse(Vibra::Confirm);
                emit albumActivated(albums_[idx].albumKey);
                return;
            } else {
                targetIdx_ = qBound(0, targetIdx_ + (offX > 0 ? 1 : -1), albums_.size() - 1);
                animTimer_->start();
                return;
            }
        }
        targetIdx_ = qBound(0, qRound(floatIdx_ + velocity_ * 2.5f), albums_.size() - 1);
        animTimer_->start();
        return;
    }
    update();

    if (albums_.isEmpty()) return;
    if (pb == 1 && btnPrev_.contains(e->pos())) {
        targetIdx_ = qMax(0, targetIdx_ - 1);
        animTimer_->start();
    } else if (pb == 2 && btnOpen_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Confirm);
        emit albumActivated(albums_[qBound(0, targetIdx_, albums_.size() - 1)].albumKey);
    } else if (pb == 3 && btnNext_.contains(e->pos())) {
        targetIdx_ = qMin(albums_.size() - 1, targetIdx_ + 1);
        animTimer_->start();
    }
}

void CoverFlowPage::onAnimTick() {
    float diff = (float)targetIdx_ - floatIdx_;
    if (fabs(diff) < 0.03f) {
        floatIdx_ = (float)targetIdx_;
        animTimer_->stop();
    } else {
        floatIdx_ += diff * 0.28f;
    }
    update();
}

} // namespace cr
