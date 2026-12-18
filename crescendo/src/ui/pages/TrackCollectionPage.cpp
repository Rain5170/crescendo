#include "ui/pages/TrackCollectionPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "library/CoverCache.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

static QString fmtDurMs(qint64 ms) {
    if (ms <= 0) return QLatin1String("0:00");
    int s = (int)(ms / 1000);
    return QString::fromLatin1("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

TrackCollectionPage::TrackCollectionPage(LibraryIndex *lib, AudioEngine *engine, Mode mode,
                                         const QString &key, int intKey, QWidget *parent)
    : Page(parent),
      lib_(lib),
      engine_(engine),
      mode_(mode),
      key_(key),
      intKey_(intKey),
      list_(new TouchList(this)),
      pressedBtn_(0),
      reorder_(false),
      dirtyWhileHidden_(false) {
    connect(list_, SIGNAL(itemActivated(int)), this, SLOT(onItemActivated(int)));
    connect(list_, SIGNAL(itemLongPressed(int)), this, SLOT(onItemLongPressed(int)));
    connect(list_, SIGNAL(itemRightActionClicked(int)), this, SLOT(onRightAction(int)));
    connect(list_, SIGNAL(itemMoveRequested(int,int)), this, SLOT(onMoveRequested(int,int)));
    if (lib_) {
        connect(lib_, SIGNAL(libraryChanged()), this, SLOT(refreshTracks()));
        connect(lib_, SIGNAL(statsChanged()), this, SLOT(onStatsChanged()));
        connect(lib_, SIGNAL(playlistsChanged()), this, SLOT(refreshTracks()));
    }
    if (engine_) {
        connect(engine_, SIGNAL(trackChanged(int)), this, SLOT(onEngineTrackChanged(int)));
    }
    refreshTracks();
}

QString TrackCollectionPage::pageId() const {
    return QLatin1String("collection");
}

QString TrackCollectionPage::breadcrumb() const {
    QString cat;
    switch (mode_) {
        case ModeAlbum: cat = trStr(Strings::TabAlbums); break;
        case ModeArtist: cat = trStr(Strings::TabArtists); break;
        case ModeFolder: cat = trStr(Strings::TabFolders); break;
        case ModeGenre: cat = trStr(Strings::Genres); break;
        case ModeYear: cat = trStr(Strings::Years); break;
        case ModeFavorites: cat = trStr(Strings::Favorites); break;
        case ModeRecent: cat = trStr(Strings::RecentPlayed); break;
        case ModeMostPlayed: cat = trStr(Strings::MostPlayed); break;
        case ModeCustomPlaylist: cat = trStr(Strings::CustomPlaylists); break;
    }
    return trStr(Strings::NavLibrary) + QString::fromUtf8(" > ") + cat;
}

void TrackCollectionPage::onShown() {
    if (dirtyWhileHidden_) refreshTracks();
    else onEngineTrackChanged(engine_ ? engine_->queueIndex() : -1);
}

void TrackCollectionPage::onStatsChanged() {
    if (mode_ == ModeFavorites || mode_ == ModeRecent || mode_ == ModeMostPlayed) {
        if (!isVisible()) dirtyWhileHidden_ = true;
        else refreshTracks();
    }
}

void TrackCollectionPage::onEngineTrackChanged(int) {
    if (!isVisible()) {
        if (mode_ == ModeRecent || mode_ == ModeMostPlayed) dirtyWhileHidden_ = true;
        return;
    }
    QString id;
    bool playing = false;
    if (engine_ && engine_->queueIndex() >= 0) {
        QueueTrack qt = engine_->currentTrack();
        id = qt.path + QLatin1Char('|') + QString::number(qt.cueStartMs);
        playing = (engine_->state() != AudioEngine::Stopped);
    }
    list_->setActiveById(id, playing);
}

void TrackCollectionPage::refreshTracks() {
    if (!lib_) return;
    if (!isVisible() && !tracks_.isEmpty()) {
        dirtyWhileHidden_ = true;
        return;
    }
    dirtyWhileHidden_ = false;
    tracks_.clear();
    trackIndices_.clear();
    albumCoverKey_.clear();
    subtitle_.clear();

    QVector<int> idxs;
    if (mode_ == ModeAlbum) {
        QVector<AlbumGroup> albs = lib_->albums();
        for (int i = 0; i < albs.size(); ++i) {
            if (albs[i].albumKey == key_) {
                idxs = albs[i].trackIndices;
                subtitle_ = albs[i].artist;
                albumCoverKey_ = key_;
                break;
            }
        }
    } else if (mode_ == ModeArtist) {
        QVector<ArtistGroup> arts = lib_->artists();
        for (int i = 0; i < arts.size(); ++i) {
            if (arts[i].artist == key_) {
                idxs = arts[i].trackIndices;
                subtitle_ = QString::fromLatin1("%1 albums").arg(arts[i].albumKeys.size());
                break;
            }
        }
    } else if (mode_ == ModeFolder) {
        QVector<CategoryGroup> flds = lib_->folders();
        for (int i = 0; i < flds.size(); ++i) {
            if (flds[i].key == key_) {
                idxs = flds[i].trackIndices;
                subtitle_ = flds[i].key;
                break;
            }
        }
    } else if (mode_ == ModeGenre) {
        QVector<CategoryGroup> gs = lib_->genres();
        for (int i = 0; i < gs.size(); ++i) {
            if (gs[i].name == key_) { idxs = gs[i].trackIndices; break; }
        }
    } else if (mode_ == ModeYear) {
        QVector<CategoryGroup> ys = lib_->years();
        for (int i = 0; i < ys.size(); ++i) {
            if (ys[i].key.toInt() == intKey_) { idxs = ys[i].trackIndices; break; }
        }
    } else if (mode_ == ModeFavorites) {
        idxs = lib_->favorites();
    } else if (mode_ == ModeRecent) {
        idxs = lib_->recentPlayed(150);
    } else if (mode_ == ModeMostPlayed) {
        idxs = lib_->mostPlayed(150);
    } else if (mode_ == ModeCustomPlaylist) {
        idxs = lib_->playlistTracks(key_);
    }

    trackIndices_ = idxs;
    for (int i = 0; i < idxs.size(); ++i) {
        tracks_.append(lib_->trackAt(idxs[i]));
    }
    if (subtitle_.isEmpty()) {
        subtitle_ = QString::fromLatin1("%1 tracks").arg(tracks_.size());
    }

    QString curPath;
    qint64 curCue = -1;
    if (engine_ && engine_->queueIndex() >= 0) {
        QueueTrack qt = engine_->currentTrack();
        curPath = qt.path;
        curCue = qt.cueStartMs;
    }

    QVector<TouchListItem> rows;
    rows.reserve(tracks_.size());
    for (int i = 0; i < tracks_.size(); ++i) {
        const TrackInfo &t = tracks_[i];
        TouchListItem it;
        it.id = t.path + QLatin1Char('|') + QString::number(t.cueStartMs);
        it.title = (t.trackNumber > 0 && mode_ == ModeAlbum)
            ? QString::fromLatin1("%1. %2").arg(t.trackNumber, 2, 10, QLatin1Char('0')).arg(t.displayTitle())
            : t.displayTitle();
        it.subtitle = t.displayArtist();
        it.badge = fmtDurMs(t.durationMs);
        it.albumKey = t.albumKey;
        it.active = (!curPath.isEmpty() && t.path == curPath && t.cueStartMs == curCue);
        it.playing = it.active && engine_ && engine_->state() != AudioEngine::Stopped;
        it.hasRightAction = true;
        it.rightActionText.clear();
        it.rightActionIcon = (mode_ == ModeCustomPlaylist) ? Icons::Close : Icons::MoreVertical;
        rows.append(it);
    }
    list_->setShowAlbumCover(mode_ != ModeAlbum);
    list_->setEmptyText(trStr(Strings::NoResults));
    list_->setItems(rows);
    relayout();
}

void TrackCollectionPage::relayout() {
    clearLintItems();
    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int btnH = Scale::minTouchPx();

    int headerH = (mode_ == ModeAlbum && !Scale::isLandscape()) ? Scale::px(108) : Scale::px(76);
    if (mode_ == ModeCustomPlaylist && Scale::isLandscape()) headerH = Scale::px(64);
    headerRect_ = QRect(margin, margin, qMax(40, width() - 2 * margin), headerH);

    coverRect_ = QRect();
    extra1BtnRect_ = QRect();
    extra2BtnRect_ = QRect();
    extra3BtnRect_ = QRect();

    int xLeft = headerRect_.left() + Scale::px(8);
    if (mode_ == ModeAlbum) {
        int cSz = headerH - Scale::px(12);
        coverRect_ = QRect(xLeft, headerRect_.top() + Scale::px(6), cSz, cSz);
        xLeft = coverRect_.right() + Scale::px(10);
    }

    int btnY = headerRect_.bottom() - btnH + 1 - Scale::px(4);
    int btnW = qMax(Scale::minTouchPx(), Scale::px(110));
    if (mode_ == ModeCustomPlaylist) {
        int smallW = qMax(Scale::minTouchPx(), Scale::px(68));
        int avail = headerRect_.right() - xLeft;
        int playW = qMax(Scale::minTouchPx(), qMin(Scale::px(110), avail - 3 * smallW - 3 * gap));
        playBtnRect_ = QRect(xLeft, btnY, playW, btnH);
        extra1BtnRect_ = QRect(playBtnRect_.right() + gap, btnY, smallW, btnH);
        extra2BtnRect_ = QRect(extra1BtnRect_.right() + gap, btnY, smallW, btnH);
        extra3BtnRect_ = QRect(extra2BtnRect_.right() + gap, btnY, smallW, btnH);
    } else {
        playBtnRect_ = QRect(xLeft, btnY, qMin(btnW, qMax(Scale::minTouchPx(), headerRect_.right() - xLeft - Scale::px(6))), btnH);
    }

    int listTop = headerRect_.bottom() + gap;
    list_->setGeometry(0, listTop, width(), qMax(40, height() - listTop));

    addHitTarget(QLatin1String("Collection.PlayAll"), playBtnRect_, false);
    if (!extra1BtnRect_.isNull()) addHitTarget(QLatin1String("Collection.E1"), extra1BtnRect_, false);
    if (!extra2BtnRect_.isNull()) addHitTarget(QLatin1String("Collection.E2"), extra2BtnRect_, false);
    if (!extra3BtnRect_.isNull()) addHitTarget(QLatin1String("Collection.E3"), extra3BtnRect_, false);

    QString titleTxt = (mode_ == ModeAlbum && !tracks_.isEmpty()) ? tracks_[0].displayAlbum()
                     : (mode_ == ModeFavorites ? trStr(Strings::Favorites)
                     : (mode_ == ModeRecent ? trStr(Strings::RecentPlayed)
                     : (mode_ == ModeMostPlayed ? trStr(Strings::MostPlayed)
                     : (mode_ == ModeYear ? QString::number(intKey_) : key_))));
    addTextItem(QLatin1String("Collection.Title"), titleTxt,
                QRect(xLeft, headerRect_.top(), qMax(20, headerRect_.right() - xLeft), Scale::px(30)),
                Scale::fontPx(th.fontTitle), true);

    QVector<HitTarget> h;
    QVector<TextItem> t;
    list_->collectLintItems(h, t, QLatin1String("Collection"));
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
    update();
}

void TrackCollectionPage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    int rad = Scale::px(th.cardRadiusBase);
    p.setPen(th.border);
    p.setBrush(th.panelAlt);
    if (rad > 0) p.drawRoundedRect(headerRect_, rad, rad);
    else p.drawRect(headerRect_);

    if (!coverRect_.isNull()) {
        p.drawPixmap(coverRect_, CoverCache::instance().getPixmap(albumCoverKey_, 120));
    }

    int xLeft = coverRect_.isNull() ? (headerRect_.left() + Scale::px(8)) : (coverRect_.right() + Scale::px(10));
    int tw = qMax(20, headerRect_.right() - Scale::px(8) - xLeft);
    QString titleTxt = (mode_ == ModeAlbum && !tracks_.isEmpty()) ? tracks_[0].displayAlbum()
                     : (mode_ == ModeFavorites ? trStr(Strings::Favorites)
                     : (mode_ == ModeRecent ? trStr(Strings::RecentPlayed)
                     : (mode_ == ModeMostPlayed ? trStr(Strings::MostPlayed)
                     : (mode_ == ModeYear ? QString::number(intKey_) : key_))));
    QFont tf = Scale::font(th.fontTitle, true);
    QFontMetrics tfm(tf);
    p.setFont(tf);
    p.setPen(th.text);
    p.drawText(QRect(xLeft, headerRect_.top() + Scale::px(2), tw, Scale::px(28)),
               Qt::AlignVCenter | Qt::AlignLeft, tfm.elidedText(titleTxt, Qt::ElideRight, tw));

    QString playLbl = trStr(mode_ == ModeAlbum ? Strings::PlayAlbum : (mode_ == ModeFolder ? Strings::PlayFolder : Strings::PlayAll));
    p.setPen(th.accent);
    p.setBrush(pressedBtn_ == 1 ? th.panelPressed : th.accent);
    if (rad > 0) p.drawRoundedRect(playBtnRect_, rad, rad);
    else p.drawRect(playBtnRect_);
    p.setFont(Scale::font(th.fontSub, true));
    p.setPen(th.accentText);
    p.drawText(playBtnRect_, Qt::AlignCenter, playLbl);

    if (!extra1BtnRect_.isNull()) {
        p.setPen(reorder_ ? th.accent : th.border);
        p.setBrush(pressedBtn_ == 2 ? th.panelPressed : (reorder_ ? th.accent : th.panel));
        if (rad > 0) p.drawRoundedRect(extra1BtnRect_, rad, rad);
        else p.drawRect(extra1BtnRect_);
        p.setPen(reorder_ ? th.accentText : th.text);
        p.drawText(extra1BtnRect_, Qt::AlignCenter, reorder_ ? trStr(Strings::Ok) : QString::fromUtf8("排序"));
    }
    if (!extra2BtnRect_.isNull()) {
        p.setPen(th.border);
        p.setBrush(pressedBtn_ == 3 ? th.panelPressed : th.panel);
        if (rad > 0) p.drawRoundedRect(extra2BtnRect_, rad, rad);
        else p.drawRect(extra2BtnRect_);
        p.setPen(th.text);
        p.drawText(extra2BtnRect_, Qt::AlignCenter, QLatin1String("M3U"));
    }
    if (!extra3BtnRect_.isNull()) {
        p.setPen(th.border);
        p.setBrush(pressedBtn_ == 4 ? th.panelPressed : th.panel);
        if (rad > 0) p.drawRoundedRect(extra3BtnRect_, rad, rad);
        else p.drawRect(extra3BtnRect_);
        p.setPen(th.danger);
        p.drawText(extra3BtnRect_, Qt::AlignCenter, QString::fromUtf8("\xc3\x97"));
    }
}

void TrackCollectionPage::mousePressEvent(QMouseEvent *e) {
    pressedBtn_ = 0;
    if (playBtnRect_.contains(e->pos())) pressedBtn_ = 1;
    else if (!extra1BtnRect_.isNull() && extra1BtnRect_.contains(e->pos())) pressedBtn_ = 2;
    else if (!extra2BtnRect_.isNull() && extra2BtnRect_.contains(e->pos())) pressedBtn_ = 3;
    else if (!extra3BtnRect_.isNull() && extra3BtnRect_.contains(e->pos())) pressedBtn_ = 4;
    update();
}

void TrackCollectionPage::mouseReleaseEvent(QMouseEvent *e) {
    int pb = pressedBtn_;
    pressedBtn_ = 0;
    update();
    if (pb == 1 && playBtnRect_.contains(e->pos())) {
        if (!tracks_.isEmpty()) {
            Vibra::instance().pulse(Vibra::Confirm);
            emit playTracksRequested(tracks_, 0);
        }
    } else if (pb == 2 && extra1BtnRect_.contains(e->pos())) {
        reorder_ = !reorder_;
        list_->setReorderMode(reorder_);
        update();
    } else if (pb == 3 && extra2BtnRect_.contains(e->pos())) {
        emit exportPlaylistRequested(key_);
    } else if (pb == 4 && extra3BtnRect_.contains(e->pos())) {
        emit deletePlaylistRequested(key_);
    }
}

void TrackCollectionPage::onItemActivated(int index) {
    if (index < 0 || index >= tracks_.size()) return;
    emit playTracksRequested(tracks_, index);
}

void TrackCollectionPage::onItemLongPressed(int index) {
    if (index < 0 || index >= tracks_.size()) return;
    emit trackMenuRequested(tracks_[index]);
}

void TrackCollectionPage::onRightAction(int index) {
    if (index < 0 || index >= tracks_.size()) return;
    if (mode_ == ModeCustomPlaylist && lib_ && index < trackIndices_.size()) {
        trackIndices_.remove(index);
        lib_->setPlaylistTracks(key_, trackIndices_);
        refreshTracks();
    } else {
        emit trackMenuRequested(tracks_[index]);
    }
}

void TrackCollectionPage::onMoveRequested(int fromIdx, int toIdx) {
    if (mode_ != ModeCustomPlaylist || !lib_) return;
    if (fromIdx < 0 || fromIdx >= trackIndices_.size() || toIdx < 0 || toIdx >= trackIndices_.size()) return;
    int tIdx = trackIndices_[fromIdx];
    trackIndices_.remove(fromIdx);
    trackIndices_.insert(toIdx, tIdx);
    lib_->setPlaylistTracks(key_, trackIndices_);
    refreshTracks();
}

} // namespace cr
