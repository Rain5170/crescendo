#include "ui/widgets/VolumeOverlay.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "core/AppStrings.h"
#include "platform/VolumeController.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

VolumeOverlay::VolumeOverlay(QWidget *parent)
    : QWidget(parent),
      level_(60),
      muted_(false),
      hideTimer_(0),
      draggingBar_(false),
      pressedMute_(false) {
    hideTimer_ = new QTimer(this);
    hideTimer_->setSingleShot(true);
    hideTimer_->setInterval(1500);
    connect(hideTimer_, SIGNAL(timeout()), this, SLOT(onHideTimer()));
    hide();
}

void VolumeOverlay::showVolume(int level, bool muted) {
    level_ = level;
    muted_ = muted;
    updateRects();
    show();
    raise();
    update();
    hideTimer_->start();
}

void VolumeOverlay::forceShowForShot(int level, bool muted) {
    level_ = level;
    muted_ = muted;
    hideTimer_->stop();
    updateRects();
    show();
    raise();
    update();
}

void VolumeOverlay::onHideTimer() {
    hide();
}

void VolumeOverlay::updateRects() {
    int pw = parentWidget() ? parentWidget()->width() : Scale::width();
    int m = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int cardW = qMin(pw - 2 * m, Scale::px(340));
    int btnSz = Scale::minTouchPx();
    int cardH = qMax(btnSz + 2 * gap, Scale::px(72));
    int x = (pw - cardW) / 2;
    int y = Scale::px(64);
    setGeometry(x, y, cardW, cardH);

    cardRect_ = QRect(0, 0, cardW, cardH);
    muteRect_ = QRect(gap, (cardH - btnSz) / 2, btnSz, btnSz);
    int pctW = Scale::px(64);
    pctRect_ = QRect(cardW - gap - pctW, 0, pctW, cardH);

    int barLeft = muteRect_.right() + gap;
    int barW = qMax(24, pctRect_.left() - gap - barLeft);
    int barH = qMax(Scale::minTouchPx(), cardH - 2 * gap);
    barRect_ = QRect(barLeft, (cardH - barH) / 2, barW, barH);
}

void VolumeOverlay::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
}

void VolumeOverlay::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, !th.style == Settings::Metro);

    int r = Scale::px(th.cardRadiusBase);
    p.setPen(QPen(th.accent, qMax(1, Scale::px(2))));
    p.setBrush(th.panel);
    if (r > 0) p.drawRoundedRect(cardRect_.adjusted(1, 1, -1, -1), r, r);
    else       p.drawRect(cardRect_.adjusted(1, 1, -1, -1));

    // Mute button
    p.setPen(Qt::NoPen);
    p.setBrush(pressedMute_ ? th.panelPressed : (muted_ ? th.danger : th.panelAlt));
    if (r > 0) p.drawRoundedRect(muteRect_, r / 2, r / 2);
    else       p.drawRect(muteRect_);
    int ico = Scale::px(24);
    QRect ir(muteRect_.center().x() - ico / 2, muteRect_.center().y() - ico / 2, ico, ico);
    Icons::draw(&p, muted_ ? Icons::VolumeMute : Icons::Volume, ir, muted_ ? Qt::white : th.text);

    // Track bar inside barRect_
    int trackH = Scale::px(12);
    QRect track(barRect_.x(), barRect_.center().y() - trackH / 2, barRect_.width(), trackH);
    p.fillRect(track, th.panelAlt);
    int fillW = muted_ ? 0 : (track.width() * level_) / 100;
    if (fillW > 0) {
        p.fillRect(track.x(), track.y(), fillW, track.height(), th.accent);
    }

    QString label = muted_ ? trStr(Strings::Muted) : QString::fromLatin1("%1%").arg(level_);
    QFont pf = Scale::font(th.fontList, true);
    p.setFont(pf);
    p.setPen(muted_ ? th.danger : th.text);
    p.drawText(pctRect_, Qt::AlignCenter, label);
}

void VolumeOverlay::applyBarPos(const QPoint &pt) {
    int rel = qBound(0, pt.x() - barRect_.x(), barRect_.width());
    int lvl = (barRect_.width() > 0) ? (rel * 100 / barRect_.width()) : 0;
    VolumeController::instance().setLevel(lvl, true);
}

void VolumeOverlay::mousePressEvent(QMouseEvent *e) {
    hideTimer_->start();
    if (muteRect_.contains(e->pos())) {
        pressedMute_ = true;
        update();
    } else if (barRect_.contains(e->pos())) {
        draggingBar_ = true;
        applyBarPos(e->pos());
    }
}

void VolumeOverlay::mouseMoveEvent(QMouseEvent *e) {
    if (draggingBar_) {
        hideTimer_->start();
        applyBarPos(e->pos());
    }
}

void VolumeOverlay::mouseReleaseEvent(QMouseEvent *e) {
    if (pressedMute_) {
        pressedMute_ = false;
        if (muteRect_.contains(e->pos())) {
            Vibra::instance().pulse(Vibra::Toggle);
            VolumeController::instance().toggleMute(true);
        }
        update();
    }
    draggingBar_ = false;
}

void VolumeOverlay::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    hits.append(HitTarget(QLatin1String("VolumeOverlay.Mute"), muteRect_.translated(pos()), false));
    hits.append(HitTarget(QLatin1String("VolumeOverlay.Bar"), barRect_.translated(pos()), false));
    QString label = muted_ ? trStr(Strings::Muted) : QString::fromLatin1("%1%").arg(level_);
    texts.append(TextItem(QLatin1String("VolumeOverlay.Pct"), label,
                          pctRect_.translated(pos()), Scale::fontPx(th.fontList), true));
}

} // namespace cr
