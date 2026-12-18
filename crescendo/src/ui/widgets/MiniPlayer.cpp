#include "ui/widgets/MiniPlayer.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "ui/Placeholder.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

MiniPlayer::MiniPlayer(QWidget *parent)
    : QWidget(parent), playing_(false), pressedTarget_(0) {
    title_ = trStr(Strings::NotPlaying);
}

int MiniPlayer::preferredHeight() const {
    return qMax(Scale::minTouchPx() + Scale::px(12), Scale::px(64));
}

int MiniPlayer::coverSizePx() const {
    int h = height() > 0 ? height() : preferredHeight();
    return qMax(Scale::px(36), h - Scale::px(14));
}

void MiniPlayer::setTrackInfo(const QString &title, const QString &artist, const QString &albumKey, bool playing) {
    QString nt = title.isEmpty() ? trStr(Strings::NotPlaying) : title;
    if (title_ == nt && artist_ == artist && albumKey_ == albumKey && playing_ == playing) return;
    title_ = nt;
    artist_ = artist;
    albumKey_ = albumKey;
    playing_ = playing;
    update();
}

void MiniPlayer::setCoverPixmap(const QPixmap &pm) {
    cover_ = pm;
    update();
}

void MiniPlayer::updateRects() {
    int m = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int h = height();
    int artSz = qMax(Scale::px(36), h - Scale::px(14));
    int btnSz = qMax(Scale::minTouchPx(), h - Scale::px(8));
    if (btnSz > h - 4) btnSz = h - 4;

    coverRect_ = QRect(m, (h - artSz) / 2, artSz, artSz);
    playBtnRect_ = QRect(width() - m - btnSz, (h - btnSz) / 2, btnSz, btnSz);
    int left = coverRect_.right() + gap;
    int right = playBtnRect_.left() - gap;
    textRect_ = QRect(left, Scale::px(4), qMax(10, right - left), h - Scale::px(8));
    barRect_ = QRect(m, 2, qMax(10, playBtnRect_.left() - m - gap), h - 4);
}

void MiniPlayer::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    updateRects();
}

void MiniPlayer::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);

    p.fillRect(rect(), th.panel);
    p.setPen(th.border);
    p.drawLine(0, 0, width(), 0);

    if (pressedTarget_ == 1) {
        p.fillRect(0, 1, playBtnRect_.left(), height() - 1, th.panelPressed);
    }

    QPixmap pm = cover_.isNull() ? Placeholder::albumArt(albumKey_, coverRect_.width()) : cover_;
    p.drawPixmap(coverRect_, pm);

    QFont f1 = Scale::font(th.fontList, true);
    QFont f2 = Scale::font(th.fontSub, false);
    QFontMetrics fm1(f1), fm2(f2);

    if (artist_.isEmpty()) {
        p.setFont(f1);
        p.setPen(th.text);
        p.drawText(textRect_, Qt::AlignVCenter | Qt::AlignLeft,
                   fm1.elidedText(title_, Qt::ElideRight, textRect_.width()));
    } else {
        QRect rTop(textRect_.x(), textRect_.y(), textRect_.width(), textRect_.height() * 55 / 100);
        QRect rBot(textRect_.x(), rTop.bottom(), textRect_.width(), textRect_.bottom() - rTop.bottom());
        p.setFont(f1);
        p.setPen(th.text);
        p.drawText(rTop, Qt::AlignBottom | Qt::AlignLeft,
                   fm1.elidedText(title_, Qt::ElideRight, rTop.width()));
        p.setFont(f2);
        p.setPen(th.textDim);
        p.drawText(rBot, Qt::AlignTop | Qt::AlignLeft,
                   fm2.elidedText(artist_, Qt::ElideRight, rBot.width()));
    }

    if (pressedTarget_ == 2) {
        p.fillRect(playBtnRect_, th.panelPressed);
    } else {
        p.fillRect(playBtnRect_, th.panelAlt);
    }
    int ico = Scale::px(24);
    QRect ir(playBtnRect_.center().x() - ico / 2, playBtnRect_.center().y() - ico / 2, ico, ico);
    Icons::draw(&p, playing_ ? Icons::Pause : Icons::Play, ir, th.accent);
}

void MiniPlayer::mousePressEvent(QMouseEvent *e) {
    if (playBtnRect_.contains(e->pos())) {
        pressedTarget_ = 2;
    } else if (barRect_.contains(e->pos())) {
        pressedTarget_ = 1;
    } else {
        pressedTarget_ = 0;
    }
    update();
}

void MiniPlayer::mouseReleaseEvent(QMouseEvent *e) {
    int prev = pressedTarget_;
    pressedTarget_ = 0;
    update();
    if (prev == 2 && playBtnRect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit playPauseClicked();
    } else if (prev == 1 && barRect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit openNowPlayingClicked();
    }
}

void MiniPlayer::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    Theme th = Theme::current();
    hits.append(HitTarget(QLatin1String("MiniPlayer.Open"), barRect_.translated(pos()), false));
    hits.append(HitTarget(QLatin1String("MiniPlayer.PlayPause"), playBtnRect_.translated(pos()), false));
    texts.append(TextItem(QLatin1String("MiniPlayer.Title"), title_,
                          textRect_.translated(pos()), Scale::fontPx(th.fontList), true));
}

} // namespace cr
