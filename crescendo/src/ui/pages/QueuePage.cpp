#include "ui/pages/QueuePage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "core/AppStrings.h"
#include "core/Settings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

QueuePage::QueuePage(AudioEngine *engine, QWidget *parent)
    : Page(parent), engine_(engine), list_(new TouchList(this)), reorder_(false), pressedBtn_(0), dirtyWhileHidden_(false) {
    connect(list_, SIGNAL(itemActivated(int)), this, SLOT(onItemActivated(int)));
    connect(list_, SIGNAL(itemRightActionClicked(int)), this, SLOT(onRightAction(int)));
    connect(list_, SIGNAL(itemMoveRequested(int,int)), this, SLOT(onMoveRequested(int,int)));
    if (engine_) {
        connect(engine_, SIGNAL(trackChanged(int)), this, SLOT(onTrackChanged(int)));
    }
    refreshQueue();
}

QString QueuePage::breadcrumb() const {
    return trStr(Strings::NavNowPlaying) + QString::fromUtf8(" > ") + trStr(Strings::QueueTitle);
}

void QueuePage::onShown() {
    if (dirtyWhileHidden_) refreshQueue();
    else if (engine_) list_->setActiveIndex(engine_->queueIndex(), engine_->state() != AudioEngine::Stopped);
}

void QueuePage::onTrackChanged(int index) {
    if (!isVisible()) {
        dirtyWhileHidden_ = true;
        return;
    }
    if (engine_ && list_->count() == engine_->queue().size()) {
        list_->setActiveIndex(index, engine_->state() != AudioEngine::Stopped);
    } else {
        refreshQueue();
    }
}

void QueuePage::refreshQueue() {
    if (!engine_) return;
    if (!isVisible() && list_->count() > 0) {
        dirtyWhileHidden_ = true;
        return;
    }
    dirtyWhileHidden_ = false;
    QVector<QueueTrack> q = engine_->queue();
    int cur = engine_->queueIndex();
    QVector<TouchListItem> rows;
    rows.reserve(q.size());
    for (int i = 0; i < q.size(); ++i) {
        TouchListItem it;
        it.title = QString::fromLatin1("%1. %2").arg(i + 1).arg(q[i].title);
        it.subtitle = q[i].artist;
        it.albumKey = q[i].albumKey;
        it.active = (i == cur);
        it.hasRightAction = true;
        it.rightActionText.clear();
        it.rightActionIcon = Icons::Close;
        rows.append(it);
    }
    list_->setShowAlbumCover(true);
    list_->setEmptyText(trStr(Strings::NotPlaying));
    list_->setItems(rows);
    relayout();
}

void QueuePage::relayout() {
    clearLintItems();
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int bh = Scale::minTouchPx();
    int bw = qMax(Scale::minTouchPx(), (width() - 2 * margin - 2 * gap) / 3);
    btnMode_ = QRect(margin, margin, bw, bh);
    btnReorder_ = QRect(btnMode_.right() + gap, margin, bw, bh);
    btnClear_ = QRect(btnReorder_.right() + gap, margin, width() - margin - (btnReorder_.right() + gap), bh);

    int listTop = btnMode_.bottom() + gap + 1;
    list_->setGeometry(0, listTop, width(), qMax(40, height() - listTop));

    addHitTarget(QLatin1String("Queue.Mode"), btnMode_, false);
    addHitTarget(QLatin1String("Queue.Reorder"), btnReorder_, false);
    addHitTarget(QLatin1String("Queue.Clear"), btnClear_, false);

    QVector<HitTarget> h;
    QVector<TextItem> t;
    list_->collectLintItems(h, t, QLatin1String("Queue"));
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
    update();
}

void QueuePage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);
    int rad = Scale::px(th.cardRadiusBase);

    Strings::Id mId = Strings::ModeSeq;
    int pm = Settings::instance().playbackMode;
    if (pm == 1) mId = Strings::ModeListLoop;
    else if (pm == 2) mId = Strings::ModeSingleLoop;
    else if (pm == 3) mId = Strings::ModeShuffle;

    QRect rs[3] = { btnMode_, btnReorder_, btnClear_ };
    QString ls[3] = { trStr(mId), reorder_ ? trStr(Strings::Ok) : QString::fromUtf8("排序"), QString::fromUtf8("\xc3\x97 ") + trStr(Strings::QueueTitle) };
    bool act[3] = { false, reorder_, false };
    bool dest[3] = { false, false, true };

    QFont f = Scale::font(th.fontSub, true);
    QFontMetrics fm(f);
    for (int i = 0; i < 3; ++i) {
        p.setPen(act[i] ? th.accent : th.border);
        p.setBrush(pressedBtn_ == (i + 1) ? th.panelPressed : (act[i] ? th.accent : th.panel));
        if (rad > 0) p.drawRoundedRect(rs[i], rad, rad);
        else p.drawRect(rs[i]);
        p.setFont(f);
        p.setPen(act[i] ? th.accentText : (dest[i] ? th.danger : th.text));
        p.drawText(rs[i].adjusted(4, 0, -4, 0), Qt::AlignCenter,
                   fm.elidedText(ls[i], Qt::ElideRight, qMax(10, rs[i].width() - 8)));
    }
}

void QueuePage::mousePressEvent(QMouseEvent *e) {
    pressedBtn_ = 0;
    if (btnMode_.contains(e->pos())) pressedBtn_ = 1;
    else if (btnReorder_.contains(e->pos())) pressedBtn_ = 2;
    else if (btnClear_.contains(e->pos())) pressedBtn_ = 3;
    update();
}

void QueuePage::mouseReleaseEvent(QMouseEvent *e) {
    int pb = pressedBtn_;
    pressedBtn_ = 0;
    update();
    if (pb == 1 && btnMode_.contains(e->pos()) && engine_) {
        Vibra::instance().pulse(Vibra::Toggle);
        int nm = (Settings::instance().playbackMode + 1) % 4;
        engine_->setPlaybackMode((AudioEngine::PlaybackMode)nm);
        update();
    } else if (pb == 2 && btnReorder_.contains(e->pos())) {
        reorder_ = !reorder_;
        list_->setReorderMode(reorder_);
        update();
    } else if (pb == 3 && btnClear_.contains(e->pos()) && engine_) {
        Vibra::instance().pulse(Vibra::Confirm);
        engine_->clearQueue();
        refreshQueue();
    }
}

void QueuePage::onItemActivated(int index) {
    if (engine_) engine_->playIndex(index);
}

void QueuePage::onRightAction(int index) {
    if (engine_) {
        engine_->removeFromQueue(index);
        refreshQueue();
    }
}

void QueuePage::onMoveRequested(int fromIdx, int toIdx) {
    if (engine_) {
        engine_->moveInQueue(fromIdx, toIdx);
        refreshQueue();
    }
}

} // namespace cr
