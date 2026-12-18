#include "ui/widgets/PocketLock.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>
#include <QTime>

namespace cr {

PocketLock::PocketLock(QWidget *parent)
    : QWidget(parent), pressed_(false) {
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    hide();
}

void PocketLock::setTrackInfo(const QString &title, const QString &artist) {
    title_ = title;
    artist_ = artist;
    if (isVisible()) update();
}

void PocketLock::lock() {
    if (parentWidget()) setGeometry(0, 0, parentWidget()->width(), parentWidget()->height());
    updateRects();
    show();
    raise();
    update();
}

void PocketLock::updateRects() {
    int margin = Scale::edgeMarginPx() + Scale::px(12);
    int w = qMax(40, width() - 2 * margin);
    int btnH = qMax(Scale::px(76), Scale::minTouchPx() + Scale::px(24));
    int btnW = qMin(w, Scale::px(260));
    int by = qMax(height() / 2 + Scale::px(20), height() - margin - btnH);
    unlockRect_ = QRect((width() - btnW) / 2, by, btnW, btnH);

    int th = Scale::px(64);
    titleRect_ = QRect(margin, qMax(margin + Scale::px(40), unlockRect_.top() - Scale::px(120)), w, th);
    hintRect_ = QRect(margin, titleRect_.bottom() + Scale::minGapPx(), w, Scale::px(44));
}

void PocketLock::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    updateRects();
}

void PocketLock::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.fillRect(rect(), QColor(6, 8, 12));

    int margin = Scale::edgeMarginPx() + Scale::px(12);
    p.setFont(Scale::font(th.fontHero, true));
    p.setPen(th.accent);
    p.drawText(QRect(margin, margin, width() - 2 * margin, Scale::px(44)),
               Qt::AlignCenter, QTime::currentTime().toString(QLatin1String("HH:mm")));

    QString t = title_.isEmpty() ? trStr(Strings::NotPlaying) : title_;
    QFont tf = Scale::font(th.fontTitle, true);
    QFontMetrics tfm(tf);
    p.setFont(tf);
    p.setPen(QColor(240, 244, 248));
    p.drawText(QRect(titleRect_.left(), titleRect_.top(), titleRect_.width(), titleRect_.height() / 2),
               Qt::AlignCenter, tfm.elidedText(t, Qt::ElideRight, titleRect_.width()));

    if (!artist_.isEmpty()) {
        p.setFont(Scale::font(th.fontSub, false));
        p.setPen(QColor(170, 178, 190));
        p.drawText(QRect(titleRect_.left(), titleRect_.top() + titleRect_.height() / 2,
                         titleRect_.width(), titleRect_.height() / 2),
                   Qt::AlignCenter, artist_);
    }

    p.setFont(Scale::font(th.fontSub, false));
    p.setPen(QColor(170, 178, 190));
    p.drawText(hintRect_, Qt::AlignCenter | Qt::TextWordWrap, trStr(Strings::PocketUnlockHint));

    int rad = (th.style == Settings::Walkman) ? Scale::px(16) : 0;
    p.setPen(QPen(th.accent, Scale::px(2)));
    p.setBrush(pressed_ ? th.accent : QColor(24, 30, 40));
    if (rad > 0) p.drawRoundedRect(unlockRect_, rad, rad);
    else p.drawRect(unlockRect_);

    int icSz = Scale::px(24);
    QRect icR(unlockRect_.left() + Scale::px(18), unlockRect_.center().y() - icSz / 2, icSz, icSz);
    Icons::draw(&p, Icons::Unlock, icR, pressed_ ? th.accentText : th.accent);

    p.setFont(Scale::font(th.fontTitle, true));
    p.setPen(pressed_ ? th.accentText : QColor(245, 248, 252));
    p.drawText(unlockRect_.adjusted(icSz + Scale::px(12), 0, -Scale::px(12), 0),
               Qt::AlignCenter, trStr(Strings::PocketLock) + QString::fromUtf8(" \xc2\xb7 ") + trStr(Strings::Ok));
}

void PocketLock::mousePressEvent(QMouseEvent *e) {
    pressed_ = unlockRect_.contains(e->pos());
    update();
}

void PocketLock::mouseReleaseEvent(QMouseEvent *e) {
    bool hit = pressed_ && unlockRect_.contains(e->pos());
    pressed_ = false;
    update();
    if (hit) {
        Vibra::instance().pulse(Vibra::Confirm);
        hide();
        emit unlocked();
    }
}

void PocketLock::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    hits.append(HitTarget(QLatin1String("PocketLock.Unlock"), unlockRect_, false));
    texts.append(TextItem(QLatin1String("PocketLock.Title"), title_.isEmpty() ? trStr(Strings::NotPlaying) : title_,
                          titleRect_, Scale::fontPx(th.fontTitle), true));
    texts.append(TextItem(QLatin1String("PocketLock.Hint"), trStr(Strings::PocketUnlockHint),
                          hintRect_, Scale::fontPx(th.fontSub), false));
}

} // namespace cr
