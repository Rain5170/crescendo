#include "ui/pages/LibraryPage.h"
#include "ui/pages/TrackCollectionPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "library/CoverCache.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

namespace cr {

// ---- AlbumGridWidget ----

AlbumGridWidget::AlbumGridWidget(QWidget *parent)
    : QWidget(parent), scrollY_(0), pressedIdx_(-1), pressY_(0), dragStartScroll_(0), dragged_(false) {}

void AlbumGridWidget::setAlbums(const QVector<AlbumGroup> &albums) {
    albums_ = albums;
    scrollY_ = 0;
    pressedIdx_ = -1;
    update();
}

void AlbumGridWidget::setEmptyText(const QString &text) {
    emptyText_ = text;
    update();
}

int AlbumGridWidget::cols() const {
    return Scale::isLandscape() ? 4 : 2;
}

int AlbumGridWidget::cellW() const {
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int c = cols();
    return qMax(Scale::minTouchPx(), (width() - 2 * margin - (c - 1) * gap) / c);
}

int AlbumGridWidget::cellH() const {
    return cellW() + Scale::px(42);
}

int AlbumGridWidget::maxScroll() const {
    if (albums_.isEmpty()) return 0;
    int c = cols();
    int rows = (albums_.size() + c - 1) / c;
    int gap = Scale::minGapPx();
    int total = 2 * gap + rows * cellH() + qMax(0, rows - 1) * gap;
    return qMax(0, total - height());
}

QRect AlbumGridWidget::cellRect(int index) const {
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int c = cols();
    int cw = cellW();
    int ch = cellH();
    int r = index / c;
    int col = index % c;
    int x = margin + col * (cw + gap);
    int y = gap + r * (ch + gap) - scrollY_;
    return QRect(x, y, cw, ch);
}

int AlbumGridWidget::indexAt(const QPoint &pt) const {
    for (int i = 0; i < albums_.size(); ++i) {
        if (cellRect(i).contains(pt)) return i;
    }
    return -1;
}

void AlbumGridWidget::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    int mx = maxScroll();
    if (scrollY_ > mx) scrollY_ = mx;
}

void AlbumGridWidget::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);

    if (albums_.isEmpty()) {
        p.setFont(Scale::font(th.fontList));
        p.setPen(th.textDim);
        p.drawText(rect().adjusted(Scale::edgeMarginPx(), 0, -Scale::edgeMarginPx(), 0),
                   Qt::AlignCenter | Qt::TextWordWrap, emptyText_);
        return;
    }

    int c = cols();
    int ch = cellH();
    int gap = Scale::minGapPx();
    int step = ch + gap;
    int firstRow = qMax(0, (scrollY_ - gap) / step);
    int lastRow = qMax(firstRow, (scrollY_ + height()) / step + 1);
    int firstIdx = qMax(0, firstRow * c);
    int lastIdx = qMin(albums_.size() - 1, (lastRow + 1) * c - 1);

    int rad = Scale::px(th.cardRadiusBase);
    QFont tf = Scale::font(th.fontSub, true);
    QFont af = Scale::font(th.fontCaption, false);
    QFontMetrics tfm(tf), afm(af);

    for (int i = firstIdx; i <= lastIdx; ++i) {
        QRect cr = cellRect(i);
        if (cr.bottom() < 0 || cr.top() > height()) continue;

        p.setPen(th.border);
        p.setBrush(i == pressedIdx_ ? th.panelPressed : th.panel);
        if (rad > 0) p.drawRoundedRect(cr, rad, rad);
        else p.drawRect(cr);

        int pad = Scale::px(6);
        int imgSz = cr.width() - 2 * pad;
        QRect imgR(cr.left() + pad, cr.top() + pad, imgSz, imgSz);
        p.drawPixmap(imgR, CoverCache::instance().getPixmap(albums_[i].albumKey, imgSz, !dragged_));

        int ty = imgR.bottom() + Scale::px(4);
        int tw = cr.width() - 2 * pad;
        AlbumGroup &ag = albums_[i];
        const int fpx = Scale::fontPx(th.fontSub) ^ (Scale::fontPx(th.fontCaption) << 8);
        if (ag.elW != tw || ag.elFontPx != fpx) {
            ag.elW = tw;
            ag.elFontPx = fpx;
            ag.elAlbum = tfm.elidedText(ag.album, Qt::ElideRight, tw);
            ag.elArtist = afm.elidedText(ag.artist, Qt::ElideRight, tw);
        }
        p.setFont(tf);
        p.setPen(th.text);
        p.drawText(QRect(cr.left() + pad, ty, tw, Scale::px(18)),
                   Qt::AlignVCenter | Qt::AlignLeft, ag.elAlbum);

        p.setFont(af);
        p.setPen(th.textDim);
        p.drawText(QRect(cr.left() + pad, ty + Scale::px(18), tw, Scale::px(16)),
                   Qt::AlignVCenter | Qt::AlignLeft, ag.elArtist);
    }
}

void AlbumGridWidget::mousePressEvent(QMouseEvent *e) {
    pressY_ = e->y();
    dragStartScroll_ = scrollY_;
    dragged_ = false;
    pressedIdx_ = indexAt(e->pos());
    update();
}

void AlbumGridWidget::mouseMoveEvent(QMouseEvent *e) {
    int dy = e->y() - pressY_;
    if (!dragged_ && qAbs(dy) > qMax(8, Scale::px(12))) {
        dragged_ = true;
        pressedIdx_ = -1;
    }
    if (dragged_) {
        scrollY_ = qBound(0, dragStartScroll_ - dy, maxScroll());
        update();
    }
}

void AlbumGridWidget::mouseReleaseEvent(QMouseEvent *e) {
    int pIdx = pressedIdx_;
    pressedIdx_ = -1;
    if (dragged_) {
        dragged_ = false;
        update();
        return;
    }
    update();
    if (pIdx >= 0 && pIdx < albums_.size() && cellRect(pIdx).contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit albumSelected(albums_[pIdx].albumKey);
    }
}

void AlbumGridWidget::wheelEvent(QWheelEvent *e) {
    scrollY_ = qBound(0, scrollY_ - e->delta() / 2, maxScroll());
    update();
    e->accept();
}

void AlbumGridWidget::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!Page::isLintEnabled() || !isVisible() || albums_.isEmpty()) return;
    Theme th = Theme::current();
    QPoint off = pos();
    for (int i = 0; i < albums_.size(); ++i) {
        QRect r = cellRect(i);
        if (r.top() < 0 || r.bottom() > height() - 1) continue;
        hits.append(HitTarget(QString::fromLatin1("Albums.Cell.%1").arg(i), r.translated(off), false));
        texts.append(TextItem(QString::fromLatin1("Albums.Txt.%1").arg(i), albums_[i].album,
                              r.adjusted(4, 2, -4, -2).translated(off), Scale::fontPx(th.fontSub), true));
    }
}

// ---- LibraryPage ----

LibraryPage::LibraryPage(LibraryIndex *lib, LibraryScanner *scanner, AudioEngine *engine,
                         int initialTab, QWidget *parent)
    : Page(parent),
      lib_(lib),
      scanner_(scanner),
      engine_(engine),
      tabs_(new TabStrip(this)),
      list_(new TouchList(this)),
      grid_(new AlbumGridWidget(this)),
      curTab_(initialTab),
      sortField_(LibraryIndex::SortTitle),
      pressedBarBtn_(0),
      scanDone_(0),
      scanTotal_(0),
      dirtyWhileHidden_(false) {
    QStringList tNames;
    tNames << trStr(Strings::TabSongs)
           << trStr(Strings::TabAlbums)
           << trStr(Strings::TabArtists)
           << trStr(Strings::TabFolders)
           << trStr(Strings::TabPlaylists);
    tabs_->setTabs(tNames);
    tabs_->setCurrentIndex(curTab_);

    connect(tabs_, SIGNAL(tabSelected(int)), this, SLOT(onTabSelected(int)));
    connect(list_, SIGNAL(itemActivated(int)), this, SLOT(onListActivated(int)));
    connect(list_, SIGNAL(itemLongPressed(int)), this, SLOT(onListLongPressed(int)));
    connect(list_, SIGNAL(itemRightActionClicked(int)), this, SLOT(onListRightAction(int)));
    connect(grid_, SIGNAL(albumSelected(QString)), this, SIGNAL(openAlbumRequested(QString)));

    if (lib_) {
        connect(lib_, SIGNAL(libraryChanged()), this, SLOT(refreshCurrentTab()));
        connect(lib_, SIGNAL(playlistsChanged()), this, SLOT(refreshCurrentTab()));
        connect(lib_, SIGNAL(statsChanged()), this, SLOT(onStatsChanged()));
    }
    if (engine_) {
        connect(engine_, SIGNAL(trackChanged(int)), this, SLOT(onEngineTrackChanged(int)));
    }
    if (scanner_) {
        connect(scanner_, SIGNAL(scanProgress(int,int,QString)), this, SLOT(onScanProgress(int,int,QString)));
        connect(scanner_, SIGNAL(scanStarted()), this, SLOT(onScanStarted()));
        connect(scanner_, SIGNAL(scanFinished(bool,int)), this, SLOT(onScanFinished(bool,int)));
    }
    refreshCurrentTab();
}

QString LibraryPage::breadcrumb() const {
    return trStr(Strings::NavHome) + QString::fromUtf8(" > ") + trStr(Strings::NavLibrary);
}

void LibraryPage::onShown() {
    if (dirtyWhileHidden_ || songCache_.isEmpty()) {
        refreshCurrentTab();
    } else if (curTab_ == TabSongs) {
        onEngineTrackChanged(engine_ ? engine_->queueIndex() : -1);
    }
}

void LibraryPage::setCurrentTab(int tab) {
    curTab_ = qBound(0, tab, 4);
    tabs_->setCurrentIndex(curTab_);
    refreshCurrentTab();
}

void LibraryPage::onTabSelected(int tab) {
    curTab_ = tab;
    refreshCurrentTab();
}

void LibraryPage::onStatsChanged() {
    if (!isVisible()) {
        dirtyWhileHidden_ = true;
        return;
    }
    if (curTab_ == TabPlaylists) refreshCurrentTab();
}

void LibraryPage::onEngineTrackChanged(int) {
    if (!isVisible()) {
        if (curTab_ == TabSongs) dirtyWhileHidden_ = true;
        return;
    }
    if (curTab_ != TabSongs) return;
    QString id;
    bool playing = false;
    if (engine_ && engine_->queueIndex() >= 0) {
        QueueTrack qt = engine_->currentTrack();
        id = qt.path + QLatin1Char('|') + QString::number(qt.cueStartMs);
        playing = (engine_->state() != AudioEngine::Stopped);
    }
    list_->setActiveById(id, playing);
}

void LibraryPage::onScanStarted() {
    scanDone_ = 0;
    scanTotal_ = 0;
    scanFile_.clear();
    relayout();
}

void LibraryPage::onScanProgress(int scanned, int total, const QString &file) {
    scanDone_ = scanned;
    scanTotal_ = total;
    scanFile_ = QFileInfo(file).fileName();
    if (!barRect_.isEmpty()) update(barRect_);
    else update();
}

void LibraryPage::onScanFinished(bool, int) {
    scanDone_ = 0;
    scanTotal_ = 0;
    scanFile_.clear();
    refreshCurrentTab();
}

static QString fmtTimeShort(qint64 ms) {
    if (ms <= 0) return QLatin1String("0:00");
    int s = (int)(ms / 1000);
    return QString::fromLatin1("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

void LibraryPage::refreshCurrentTab() {
    if (!lib_) return;
    if (!isVisible() && !songCache_.isEmpty()) {
        dirtyWhileHidden_ = true;
        return;
    }
    dirtyWhileHidden_ = false;

    bool showGrid = (curTab_ == TabAlbums);
    grid_->setVisible(showGrid);
    list_->setVisible(!showGrid);

    QString curPath;
    qint64 curCue = -1;
    if (engine_ && engine_->queueIndex() >= 0) {
        QueueTrack qt = engine_->currentTrack();
        curPath = qt.path;
        curCue = qt.cueStartMs;
    }

    if (curTab_ == TabSongs) {
        songCache_.clear();
        QVector<int> idxs = lib_->allTrackIndices(sortField_);
        QVector<TouchListItem> rows;
        rows.reserve(idxs.size());
        songCache_.reserve(idxs.size());
        for (int i = 0; i < idxs.size(); ++i) {
            TrackInfo t = lib_->trackAt(idxs[i]);
            songCache_.append(t);
            TouchListItem it;
            it.id = t.path + QLatin1Char('|') + QString::number(t.cueStartMs);
            it.title = t.displayTitle();
            it.subtitle = t.displayArtist() + QString::fromUtf8(" \xc2\xb7 ") + t.displayAlbum();
            it.badge = fmtTimeShort(t.durationMs);
            it.albumKey = t.albumKey;
            it.active = (!curPath.isEmpty() && t.path == curPath && t.cueStartMs == curCue);
            it.playing = it.active && engine_ && engine_->state() != AudioEngine::Stopped;
            it.hasRightAction = true;
            it.rightActionText.clear();   // TouchList draws the 3-dot icon
            rows.append(it);
        }
        list_->setShowAlbumCover(true);
        list_->setEmptyText(trStr(Strings::EmptyLibrary));
        list_->setItems(rows);
    } else if (curTab_ == TabAlbums) {
        grid_->setEmptyText(trStr(Strings::EmptyLibrary));
        grid_->setAlbums(lib_->albums());
    } else if (curTab_ == TabArtists) {
        artistCache_ = lib_->artists();
        QVector<TouchListItem> rows;
        rows.reserve(artistCache_.size());
        for (int i = 0; i < artistCache_.size(); ++i) {
            TouchListItem it;
            it.title = artistCache_[i].artist;
            it.subtitle = QString::number(artistCache_[i].albumKeys.size())
                + QString::fromUtf8(" albums \xc2\xb7 ")
                + QString::number(artistCache_[i].trackIndices.size())
                + QLatin1String(" tracks");
            rows.append(it);
        }
        list_->setShowAlbumCover(false);
        list_->setEmptyText(trStr(Strings::EmptyLibrary));
        list_->setItems(rows);
    } else if (curTab_ == TabFolders) {
        folderCache_ = lib_->folders();
        QVector<TouchListItem> rows;
        rows.reserve(folderCache_.size());
        for (int i = 0; i < folderCache_.size(); ++i) {
            TouchListItem it;
            it.title = folderCache_[i].name;
            it.subtitle = folderCache_[i].key;
            it.badge = QString::number(folderCache_[i].trackIndices.size());
            rows.append(it);
        }
        list_->setShowAlbumCover(false);
        list_->setEmptyText(trStr(Strings::EmptyLibrary));
        list_->setItems(rows);
    } else if (curTab_ == TabPlaylists) {
        customPlaylistCache_ = lib_->playlistNames();
        QVector<TouchListItem> rows;
        // 5 built-in / more category entries: Favorites, Recent, MostPlayed, Genres, Years
        TouchListItem f; f.title = trStr(Strings::Favorites); f.badge = QString::number(lib_->favorites().size()); f.accent = true; rows.append(f);
        TouchListItem r; r.title = trStr(Strings::RecentPlayed); r.badge = QString::number(lib_->recentPlayed(150).size()); rows.append(r);
        TouchListItem m; m.title = trStr(Strings::MostPlayed); m.badge = QString::number(lib_->mostPlayed(150).size()); rows.append(m);
        TouchListItem g; g.title = trStr(Strings::Genres); g.badge = QString::number(lib_->genres().size()); rows.append(g);
        TouchListItem y; y.title = trStr(Strings::Years); y.badge = QString::number(lib_->years().size()); rows.append(y);
        for (int i = 0; i < customPlaylistCache_.size(); ++i) {
            TouchListItem c;
            c.title = customPlaylistCache_[i];
            c.subtitle = trStr(Strings::CustomPlaylists);
            rows.append(c);
        }
        list_->setShowAlbumCover(false);
        list_->setEmptyText(trStr(Strings::NoResults));
        list_->setItems(rows);
    }
    relayout();
}

void LibraryPage::relayout() {
    clearLintItems();
    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int tabH = tabs_->preferredHeight();
    tabs_->setGeometry(0, gap, width(), tabH);

    bool scanning = (scanner_ && scanner_->isScanning());
    bool showBar = scanning || (curTab_ == TabSongs) || (curTab_ == TabAlbums) || (curTab_ == TabPlaylists);
    int barH = showBar ? Scale::minTouchPx() : 0;

    btn1Rect_ = QRect();
    btn2Rect_ = QRect();
    btn3Rect_ = QRect();

    int y = gap + tabH + gap;
    if (showBar) {
        barRect_ = QRect(margin, y, qMax(40, width() - 2 * margin), barH);
        if (scanning) {
            int cw = qMax(Scale::minTouchPx(), Scale::px(82));
            btn1Rect_ = QRect(barRect_.right() - cw + 1, y, cw, barH);
            addHitTarget(QLatin1String("Library.CancelScan"), btn1Rect_, false);
        } else if (curTab_ == TabSongs) {
            int bw = qMax(Scale::minTouchPx(), (barRect_.width() - 2 * gap) / 3);
            btn1Rect_ = QRect(barRect_.left(), y, bw, barH);
            btn2Rect_ = QRect(btn1Rect_.right() + gap, y, bw, barH);
            btn3Rect_ = QRect(btn2Rect_.right() + gap, y, barRect_.right() - (btn2Rect_.right() + gap) + 1, barH);
            addHitTarget(QLatin1String("Library.PlayAll"), btn1Rect_, false);
            addHitTarget(QLatin1String("Library.Sort"), btn2Rect_, false);
            addHitTarget(QLatin1String("Library.Scan"), btn3Rect_, false);
        } else if (curTab_ == TabAlbums) {
            int bw = qMax(Scale::minTouchPx(), (barRect_.width() - gap) / 2);
            btn1Rect_ = QRect(barRect_.left(), y, bw, barH);
            btn2Rect_ = QRect(btn1Rect_.right() + gap, y, barRect_.right() - (btn1Rect_.right() + gap) + 1, barH);
            addHitTarget(QLatin1String("Library.CoverFlow"), btn1Rect_, false);
            addHitTarget(QLatin1String("Library.Scan"), btn2Rect_, false);
        } else if (curTab_ == TabPlaylists) {
            int bw = qMax(Scale::minTouchPx(), (barRect_.width() - gap) / 2);
            btn1Rect_ = QRect(barRect_.left(), y, bw, barH);
            btn2Rect_ = QRect(btn1Rect_.right() + gap, y, barRect_.right() - (btn1Rect_.right() + gap) + 1, barH);
            addHitTarget(QLatin1String("Library.NewPl"), btn1Rect_, false);
            addHitTarget(QLatin1String("Library.ImpM3u"), btn2Rect_, false);
        }
        y += barH + gap;
    }

    int contentH = qMax(40, height() - y);
    list_->setGeometry(0, y, width(), contentH);
    grid_->setGeometry(0, y, width(), contentH);

    QVector<HitTarget> h;
    QVector<TextItem> t;
    tabs_->collectLintItems(h, t, QLatin1String("Library.Tabs"));
    if (grid_->isVisible()) grid_->collectLintItems(h, t);
    else list_->collectLintItems(h, t, QLatin1String("Library"));

    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
    Q_UNUSED(th);
    update();
}

void LibraryPage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);
    int rad = Scale::px(th.cardRadiusBase);

    bool scanning = (scanner_ && scanner_->isScanning());
    if (scanning) {
        p.setPen(th.border);
        p.setBrush(th.panelAlt);
        p.drawRect(QRect(barRect_.left(), barRect_.top(), qMax(20, btn1Rect_.left() - Scale::minGapPx() - barRect_.left()), barRect_.height()));
        QRect progR(barRect_.left(), barRect_.top(), qMax(20, btn1Rect_.left() - Scale::minGapPx() - barRect_.left()), barRect_.height());
        if (scanTotal_ > 0) {
            int fw = progR.width() * qMin(scanDone_, scanTotal_) / qMax(1, scanTotal_);
            p.fillRect(QRect(progR.left(), progR.top(), fw, progR.height()), th.accent);
        }
        p.setFont(Scale::font(th.fontSub, false));
        p.setPen(th.text);
        p.drawText(progR.adjusted(8, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft,
                   QString::fromLatin1("%1 (%2/%3) %4").arg(trStr(Strings::Scanning)).arg(scanDone_).arg(scanTotal_).arg(scanFile_));

        p.setPen(th.danger);
        p.setBrush(pressedBarBtn_ == 1 ? th.panelPressed : th.panel);
        if (rad > 0) p.drawRoundedRect(btn1Rect_, rad, rad);
        else p.drawRect(btn1Rect_);
        p.setFont(Scale::font(th.fontSub, true));
        p.drawText(btn1Rect_, Qt::AlignCenter, trStr(Strings::Cancel));
        return;
    }

    QString b1, b2, b3;
    bool p1 = false;
    if (curTab_ == TabSongs) {
        b1 = trStr(Strings::PlayAll); p1 = true;
        Strings::Id sId = Strings::SortTitle;
        if (sortField_ == LibraryIndex::SortArtist) sId = Strings::SortArtist;
        else if (sortField_ == LibraryIndex::SortAlbum) sId = Strings::SortAlbum;
        else if (sortField_ == LibraryIndex::SortDuration) sId = Strings::SortDuration;
        else if (sortField_ == LibraryIndex::SortAdded) sId = Strings::SortAdded;
        b2 = trStr(sId);
        b3 = trStr(Strings::ScanLibrary);
    } else if (curTab_ == TabAlbums) {
        b1 = trStr(Strings::NavCoverFlow);
        b2 = trStr(Strings::ScanLibrary);
    } else if (curTab_ == TabPlaylists) {
        b1 = trStr(Strings::NewPlaylist); p1 = true;
        b2 = trStr(Strings::ImportM3u);
    }

    QRect rects[3] = { btn1Rect_, btn2Rect_, btn3Rect_ };
    QString lbls[3] = { b1, b2, b3 };
    bool prim[3] = { p1, false, false };

    QFont f = Scale::font(th.fontSub, true);
    QFontMetrics fm(f);
    for (int i = 0; i < 3; ++i) {
        if (rects[i].isNull() || lbls[i].isEmpty()) continue;
        p.setPen(prim[i] ? th.accent : th.border);
        p.setBrush(pressedBarBtn_ == (i + 1) ? th.panelPressed : (prim[i] ? th.accent : th.panel));
        if (rad > 0) p.drawRoundedRect(rects[i], rad, rad);
        else p.drawRect(rects[i]);
        p.setFont(f);
        p.setPen(prim[i] ? th.accentText : th.text);
        p.drawText(rects[i].adjusted(4, 0, -4, 0), Qt::AlignCenter,
                   fm.elidedText(lbls[i], Qt::ElideRight, qMax(10, rects[i].width() - 8)));
    }
}

void LibraryPage::mousePressEvent(QMouseEvent *e) {
    pressedBarBtn_ = 0;
    if (!btn1Rect_.isNull() && btn1Rect_.contains(e->pos())) pressedBarBtn_ = 1;
    else if (!btn2Rect_.isNull() && btn2Rect_.contains(e->pos())) pressedBarBtn_ = 2;
    else if (!btn3Rect_.isNull() && btn3Rect_.contains(e->pos())) pressedBarBtn_ = 3;
    update();
}

void LibraryPage::mouseReleaseEvent(QMouseEvent *e) {
    int pb = pressedBarBtn_;
    pressedBarBtn_ = 0;
    update();

    bool scanning = (scanner_ && scanner_->isScanning());
    if (scanning) {
        if (pb == 1 && btn1Rect_.contains(e->pos())) {
            scanner_->cancelScan();
        }
        return;
    }

    if (pb == 1 && btn1Rect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        if (curTab_ == TabSongs && !songCache_.isEmpty()) emit playTracksRequested(songCache_, 0);
        else if (curTab_ == TabAlbums) emit openCoverFlowRequested();
        else if (curTab_ == TabPlaylists) emit newPlaylistRequested();
    } else if (pb == 2 && btn2Rect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        if (curTab_ == TabSongs) {
            sortField_ = (LibraryIndex::SortField)(((int)sortField_ + 1) % 5);
            refreshCurrentTab();
        } else if (curTab_ == TabAlbums) {
            emit scanRequested();
        } else if (curTab_ == TabPlaylists) {
            emit importM3uRequested();
        }
    } else if (pb == 3 && btn3Rect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        if (curTab_ == TabSongs) emit scanRequested();
    }
}

void LibraryPage::onListActivated(int index) {
    if (curTab_ == TabSongs) {
        if (index >= 0 && index < songCache_.size()) emit playTracksRequested(songCache_, index);
    } else if (curTab_ == TabArtists) {
        if (index >= 0 && index < artistCache_.size()) emit openArtistRequested(artistCache_[index].artist);
    } else if (curTab_ == TabFolders) {
        if (index >= 0 && index < folderCache_.size()) emit openFolderRequested(folderCache_[index].key);
    } else if (curTab_ == TabPlaylists) {
        if (index == 0) emit openSmartPlaylistRequested(TrackCollectionPage::ModeFavorites);
        else if (index == 1) emit openSmartPlaylistRequested(TrackCollectionPage::ModeRecent);
        else if (index == 2) emit openSmartPlaylistRequested(TrackCollectionPage::ModeMostPlayed);
        else if (index == 3) emit openGenresRequested();
        else if (index == 4) emit openYearsRequested();
        else {
            int cIdx = index - 5;
            if (cIdx >= 0 && cIdx < customPlaylistCache_.size()) {
                emit openCustomPlaylistRequested(customPlaylistCache_[cIdx]);
            }
        }
    }
}

void LibraryPage::onListLongPressed(int index) {
    if (curTab_ == TabSongs && index >= 0 && index < songCache_.size()) {
        emit trackMenuRequested(songCache_[index]);
    }
}

void LibraryPage::onListRightAction(int index) {
    onListLongPressed(index);
}

} // namespace cr
