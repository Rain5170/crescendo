#include "ui/pages/NowPlayingPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "library/CoverCache.h"
#include "platform/VolumeController.h"
#include "platform/Vibra.h"
#include "core/AppStrings.h"
#include "core/Settings.h"
#include <QMouseEvent>
#include <QPainter>
#include <QFontMetrics>

namespace cr {

static QString fmtMs(qint64 ms) {
    if (ms < 0) ms = 0;
    int s = (int)(ms / 1000);
    return QString::fromLatin1("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

NowPlayingPage::NowPlayingPage(AudioEngine *engine, LibraryIndex *lib, QWidget *parent)
    : Page(parent),
      engine_(engine),
      lib_(lib),
      seekSlider_(new Slider(this)),
      volSlider_(new Slider(this)),
      showLyrics_(false),
      favorite_(false),
      seekPreviewMs_(-1),
      lastPosSec_(-1),
      lastLyricIdx_(-1),
      pressedId_(0),
      metaTrackIdx_(-2),
      metaHwPath_(-1),
      lrcElideW_(-1),
      lrcElideFontPx_(-1) {
    seekSlider_->setRange(0, 1000);
    volSlider_->setRange(0, 100);

    connect(seekSlider_, SIGNAL(sliderMoved(int)), this, SLOT(onSeekMoved(int)));
    connect(seekSlider_, SIGNAL(sliderReleased(int)), this, SLOT(onSeekReleased(int)));
    connect(volSlider_, SIGNAL(sliderMoved(int)), this, SLOT(onVolMoved(int)));

    if (engine_) {
        connect(engine_, SIGNAL(stateChanged(int)), this, SLOT(onStateChanged(int)));
        connect(engine_, SIGNAL(trackChanged(int)), this, SLOT(onTrackChanged(int)));
        connect(engine_, SIGNAL(positionChanged(qint64)), this, SLOT(onPositionChanged(qint64)));
        connect(engine_, SIGNAL(durationChanged(qint64)), this, SLOT(onDurationChanged(qint64)));
    }
    if (lib_) {
        connect(lib_, SIGNAL(statsChanged()), this, SLOT(onStatsChanged()));
    }
    connect(&VolumeController::instance(), SIGNAL(volumeChanged(int,bool,bool)),
            this, SLOT(onVolumeChanged(int,bool,bool)));

    syncAll();
}

QString NowPlayingPage::breadcrumb() const {
    return trStr(Strings::NavNowPlaying);
}

void NowPlayingPage::onShown() {
    // Settings (DRE / calibration / spatial) may have changed while another
    // page (e.g. the effects drawer) was on top.
    badgeCache_ = QString();
    syncAll();
    relayout();
}

void NowPlayingPage::onStateChanged(int) { update(); }

void NowPlayingPage::onTrackChanged(int) {
    syncAll();
    update();
}

void NowPlayingPage::onDurationChanged(qint64) {
    syncAll();
    update();
}

void NowPlayingPage::onPositionChanged(qint64 ms) {
    if (!isVisible() || (window() && window()->isMinimized())) return;
    if (!seekSlider_->isDragging() && engine_) {
        qint64 dur = qMax((qint64)1, engine_->durationMs());
        int val = (int)(qMin(ms, dur) * 1000 / dur);
        seekSlider_->setValue(val);
        qint64 sec = ms / 1000LL;
        if (sec != lastPosSec_) {
            lastPosSec_ = sec;
            seekSlider_->setLabel(fmtMs(ms));
        }
        seekSlider_->setValueText(fmtMs(dur));
    }
    if (showLyrics_ && !lrcLines_.isEmpty()) {
        int activeIdx = LrcParser::activeLineIndex(lrcLines_, ms);
        if (activeIdx != lastLyricIdx_) {
            lastLyricIdx_ = activeIdx;
            if (!coverRect_.isEmpty()) update(coverRect_);
            else update();
        }
    }
}

void NowPlayingPage::onVolumeChanged(int level, bool muted, bool) {
    volSlider_->setValue(level);
    volSlider_->setLabel(trStr(Strings::VolumeTitle));
    volSlider_->setValueText(muted ? trStr(Strings::Muted) : QString::fromLatin1("%1%").arg(level));
    update();
}

void NowPlayingPage::onSeekMoved(int val) {
    if (!engine_) return;
    qint64 dur = qMax((qint64)0, engine_->durationMs());
    seekPreviewMs_ = dur * val / 1000;
    seekSlider_->setLabel(fmtMs(seekPreviewMs_));
    seekSlider_->setValueText(fmtMs(dur));
}

void NowPlayingPage::onSeekReleased(int val) {
    if (!engine_) return;
    qint64 dur = qMax((qint64)0, engine_->durationMs());
    qint64 target = dur * val / 1000;
    seekPreviewMs_ = -1;
    engine_->seekToMs(target);
}

void NowPlayingPage::onVolMoved(int val) {
    VolumeController::instance().setLevel(val, false);
}

void NowPlayingPage::onStatsChanged() {
    invalidateEngineCaches();
    updateFavoriteState();
    update();
}

void NowPlayingPage::updateFavoriteState() {
    favorite_ = false;
    if (!lib_ || !engine_ || engine_->queueIndex() < 0) return;
    QueueTrack qt = engine_->currentTrack();
    int idx = lib_->findTrack(qt.path, qt.cueStartMs);
    if (idx >= 0) favorite_ = lib_->trackAt(idx).favorite;
}

void NowPlayingPage::loadLyricsForCurrent() {
    lrcElideW_ = -1; lrcElide_.clear();
    lastLyricIdx_ = -1;
    if (!engine_ || engine_->queueIndex() < 0) {
        lrcLines_.clear();
        loadedLrcPath_.clear();
        return;
    }
    QueueTrack qt = engine_->currentTrack();
    QString lrcFile = LrcParser::findSidecarLrc(qt.path);
    if (lrcFile == loadedLrcPath_) return;
    lrcLines_.clear();
    loadedLrcPath_ = lrcFile;
    if (!lrcFile.isEmpty()) {
        lrcLines_ = LrcParser::parseFile(lrcFile);
    }
}

void NowPlayingPage::syncAll() {
    loadLyricsForCurrent();
    updateFavoriteState();
    lastPosSec_ = -1;
    VolumeController &vc = VolumeController::instance();
    volSlider_->setValue(vc.level());
    volSlider_->setLabel(trStr(Strings::VolumeTitle));
    volSlider_->setValueText(vc.isMuted() ? trStr(Strings::Muted) : QString::fromLatin1("%1%").arg(vc.level()));
    if (engine_) {
        qint64 pos = engine_->positionMs();
        qint64 dur = engine_->durationMs();
        int val = (dur > 0) ? (int)(qMin(pos, dur) * 1000 / dur) : 0;
        lastPosSec_ = pos / 1000LL;
        seekSlider_->setValue(val);
        seekSlider_->setLabel(fmtMs(pos));
        seekSlider_->setValueText(fmtMs(dur));
    }
}

void NowPlayingPage::relayout() {
    clearLintItems();
    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int btnH = Scale::minTouchPx();

    int w = width();
    int h = height();
    if (w < 40 || h < 40) return;

    int utilH = btnH;
    int playBtnH = qMax(btnH, Scale::px(54));
    int seekH = seekSlider_->preferredHeight();
    int volH = volSlider_->preferredHeight();

    if (Scale::isLandscape()) {
        int covSz = qMin(h - 2 * margin, qMax(Scale::px(140), w * 38 / 100));
        covSz = qMax(Scale::px(110), covSz);
        coverRect_ = QRect(margin, (h - covSz) / 2, covSz, covSz);

        int rx = coverRect_.right() + Scale::px(12);
        int rw = qMax(80, w - margin - rx);

        int lyrW = qMax(btnH, Scale::px(64));
        lyricsToggleRect_ = QRect(w - margin - lyrW, margin, lyrW, btnH);
        titleRect_ = QRect(rx, margin, qMax(40, lyricsToggleRect_.left() - gap - rx), Scale::px(28));
        artistRect_ = QRect(rx, titleRect_.bottom() + Scale::px(2), titleRect_.width(), Scale::px(22));
        metaRect_ = QRect(rx, artistRect_.bottom() + Scale::px(2), rw, Scale::px(22));

        int utilY = h - margin - utilH;
        int utilGap = gap;
        int uw = qMax(btnH, (rw - 4 * utilGap) / 5);
        for (int i = 0; i < 5; ++i) {
            int ux = rx + i * (uw + utilGap);
            int curW = (i == 4) ? (w - margin - ux) : uw;
            utilRects_[i] = QRect(ux, utilY, curW, utilH);
        }

        int transY = utilY - gap - playBtnH;
        int tbw = qMax(btnH, (rw - 2 * gap) / 3);
        btnPrev_ = QRect(rx, transY + (playBtnH - btnH) / 2, tbw, btnH);
        btnPlay_ = QRect(btnPrev_.right() + gap, transY, tbw, playBtnH);
        btnNext_ = QRect(btnPlay_.right() + gap, transY + (playBtnH - btnH) / 2, w - margin - (btnPlay_.right() + gap), btnH);

        int volY = transY - gap - volH;
        int seekY = volY - gap - seekH;
        if (seekY >= metaRect_.bottom() + gap) {
            volSlider_->show();
            volSlider_->setGeometry(rx, volY, rw, volH);
            seekSlider_->setGeometry(rx, seekY, rw, seekH);
        } else {
            volSlider_->hide();
            seekSlider_->setGeometry(rx, transY - gap - seekH, rw, seekH);
        }
        badgeRect_ = QRect(rx, metaRect_.bottom() + Scale::px(2), rw, Scale::px(24));
    } else {
        int innerW = w - 2 * margin;
        int lyrW = qMax(btnH, Scale::px(68));
        lyricsToggleRect_ = QRect(w - margin - lyrW, margin, lyrW, btnH);
        titleRect_ = QRect(margin, margin, qMax(40, lyricsToggleRect_.left() - gap - margin), Scale::px(28));
        artistRect_ = QRect(margin, titleRect_.bottom() + Scale::px(2), titleRect_.width(), Scale::px(22));
        metaRect_ = QRect(margin, artistRect_.bottom() + Scale::px(2), innerW, Scale::px(20));

        int utilY = h - margin - utilH;
        int uw = qMax(btnH, (innerW - 4 * gap) / 5);
        for (int i = 0; i < 5; ++i) {
            int ux = margin + i * (uw + gap);
            int curW = (i == 4) ? (w - margin - ux) : uw;
            utilRects_[i] = QRect(ux, utilY, curW, utilH);
        }

        int transY = utilY - gap - playBtnH;
        int tbw = qMax(btnH, (innerW - 2 * gap) / 3);
        btnPrev_ = QRect(margin, transY + (playBtnH - btnH) / 2, tbw, btnH);
        btnPlay_ = QRect(btnPrev_.right() + gap, transY, tbw, playBtnH);
        btnNext_ = QRect(btnPlay_.right() + gap, transY + (playBtnH - btnH) / 2, w - margin - (btnPlay_.right() + gap), btnH);

        int volY = transY - gap - volH;
        int seekY = volY - gap - seekH;
        volSlider_->show();
        volSlider_->setGeometry(margin, volY, innerW, volH);
        seekSlider_->setGeometry(margin, seekY, innerW, seekH);

        int topAfterMeta = metaRect_.bottom() + Scale::px(4);
        int availCovH = qMax(Scale::px(80), seekY - gap - Scale::px(26) - topAfterMeta);
        int covSz = qMin(innerW, availCovH);
        coverRect_ = QRect((w - covSz) / 2, topAfterMeta, covSz, covSz);
        badgeRect_ = QRect(margin, coverRect_.bottom() + Scale::px(4), innerW, Scale::px(22));
    }

    addHitTarget(QLatin1String("NP.Lyrics"), lyricsToggleRect_, false);
    addHitTarget(QLatin1String("NP.Prev"), btnPrev_, false);
    addHitTarget(QLatin1String("NP.Play"), btnPlay_, false);
    addHitTarget(QLatin1String("NP.Next"), btnNext_, false);
    for (int i = 0; i < 5; ++i) {
        addHitTarget(QString::fromLatin1("NP.Util.%1").arg(i), utilRects_[i], false);
    }
    {
        QVector<HitTarget> sh;
        QVector<TextItem> st;
        seekSlider_->collectLintItems(sh, st, QLatin1String("NP.Seek"));
        if (volSlider_->isVisible()) volSlider_->collectLintItems(sh, st, QLatin1String("NP.Vol"));
        for (int i = 0; i < sh.size(); ++i) addHitTarget(sh[i].name, sh[i].rect, sh[i].allowEdge);
        for (int i = 0; i < st.size(); ++i) addTextItem(st[i].name, st[i].text, st[i].rect, st[i].fontPx, st[i].singleLine);
    }

    QString tStr = (engine_ && engine_->queueIndex() >= 0) ? engine_->currentTrack().title : trStr(Strings::NotPlaying);
    addTextItem(QLatin1String("NP.Title"), tStr, titleRect_, Scale::fontPx(th.fontTitle), true);
    update();
}

void NowPlayingPage::invalidateEngineCaches() {
    metaTrackIdx_ = -2;
    badgeCache_ = QString();
    metaCache_ = QString();
}

void NowPlayingPage::rebuildMetaCache() {
    const int idx = engine_ ? engine_->queueIndex() : -1;
    const int hw = engine_ ? (engine_->isHardwarePath() ? 1 : 0) : -1;
    if (idx == metaTrackIdx_ && hw == metaHwPath_) return;
    metaTrackIdx_ = idx;
    metaHwPath_ = hw;
    if (idx < 0 || !engine_) {
        metaCache_ = trStr(Strings::EmptyLibrary);
        return;
    }
    QString dot = QString::fromUtf8(" \xc2\xb7 ");
    metaCache_ = (engine_->codecName().isEmpty() ? QLatin1String("PCM") : engine_->codecName())
        + dot + QString::fromLatin1("%1Hz").arg(engine_->sampleRate())
        + dot + QString::fromLatin1("%1bit").arg(engine_->bitsPerSample());
    if (engine_->bitrateKbps() > 0) {
        metaCache_ += dot + QString::fromLatin1("%1kbps").arg(engine_->bitrateKbps());
        if (engine_->isVbr()) metaCache_ += QLatin1String(" VBR");
    }
}

void NowPlayingPage::rebuildBadgeCache() {
    if (!badgeCache_.isNull()) return;
    QStringList badges;
    Settings &st = Settings::instance();
    const bool hasTrack = (engine_ && engine_->queueIndex() >= 0);
    if (hasTrack && engine_->isHardwarePath()) badges << trStr(Strings::HwDecodeBadge);
    else {
        if (st.dreLevel > 0) badges << QString::fromLatin1("DRE %1").arg(st.dreLevel);
        else if (hasTrack && engine_->bitrateKbps() > 0 && engine_->bitrateKbps() <= 160) badges << trStr(Strings::DreSuggest);
        if (st.calibrationEnabled && !st.calibrationPath.isEmpty()) badges << QLatin1String("CAL");
        if (st.hrtfPreset > 0) badges << trStr(Strings::SpatialLabel);
    }
    badgeCache_ = badges.isEmpty() ? QString() : badges.join(QLatin1String("  |  "));
}

void NowPlayingPage::rebuildLyricElide(int width) {
    Theme th = Theme::current();
    // Elide with the bold (wider) face so both faces fit; lines are drawn in
    // either regular or bold, so the bold width is the safe bound.
    QFontMetrics fm(Scale::font(th.fontList, true));
    int fontPx = Scale::fontPx(th.fontList);
    if (width == lrcElideW_ && fontPx == lrcElideFontPx_ && lrcElide_.size() == lrcLines_.size()) return;
    lrcElideW_ = width;
    lrcElideFontPx_ = fontPx;
    lrcElide_.resize(lrcLines_.size());
    for (int i = 0; i < lrcLines_.size(); ++i)
        lrcElide_[i] = fm.elidedText(lrcLines_[i].text, Qt::ElideRight, width);
}

void NowPlayingPage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, th.style == Settings::Walkman);
    int rad = Scale::px(th.cardRadiusBase);

    bool hasTrack = (engine_ && engine_->queueIndex() >= 0);
    QueueTrack qt = hasTrack ? engine_->currentTrack() : QueueTrack();

    QString titleTxt = hasTrack ? qt.title : trStr(Strings::NotPlaying);
    QString artistTxt = hasTrack ? qt.artist : QString();
    rebuildMetaCache();
    const QString &metaTxt = metaCache_;

    QFont tf = Scale::font(th.fontTitle, true);
    QFontMetrics tfm(tf);
    p.setFont(tf);
    p.setPen(th.text);
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignLeft, tfm.elidedText(titleTxt, Qt::ElideRight, titleRect_.width()));

    QFont af = Scale::font(th.fontSub, false);
    QFontMetrics afm(af);
    p.setFont(af);
    p.setPen(th.textDim);
    p.drawText(artistRect_, Qt::AlignVCenter | Qt::AlignLeft, afm.elidedText(artistTxt, Qt::ElideRight, artistRect_.width()));

    p.setFont(Scale::font(th.fontCaption, false));
    p.setPen(th.accent);
    p.drawText(metaRect_, Qt::AlignVCenter | Qt::AlignLeft, metaTxt);

    // Lyrics toggle button
    p.setPen(showLyrics_ ? th.accent : th.border);
    p.setBrush(pressedId_ == 20 ? th.panelPressed : (showLyrics_ ? th.accent : th.panel));
    if (rad > 0) p.drawRoundedRect(lyricsToggleRect_, rad, rad);
    else p.drawRect(lyricsToggleRect_);
    p.setFont(Scale::font(th.fontCaption, true));
    p.setPen(showLyrics_ ? th.accentText : th.text);
    p.drawText(lyricsToggleRect_, Qt::AlignCenter, trStr(Strings::LyricsLabel));

    // Cover OR Lyrics view
    p.setPen(th.border);
    p.setBrush(th.panelAlt);
    if (rad > 0) p.drawRoundedRect(coverRect_, rad, rad);
    else p.drawRect(coverRect_);

    if (showLyrics_) {
        // The lyric block is measured against the *inner* area and the whole
        // block is clamped + vertically centred inside it, so a line can never
        // be half-drawn past the cover edge. Long lines are elided instead of
        // being cut mid-glyph.
        int pad = Scale::px(10);
        QRect area = coverRect_.adjusted(pad, pad, -pad, -pad);
        if (lrcLines_.isEmpty()) {
            p.setFont(Scale::font(th.fontList, false));
            p.setPen(th.textDim);
            p.drawText(area, Qt::AlignCenter | Qt::TextWordWrap, trStr(Strings::NoLyrics));
        } else {
            qint64 posMs = engine_ ? engine_->positionMs() : 0;
            int activeIdx = LrcParser::activeLineIndex(lrcLines_, posMs);
            if (activeIdx < 0) activeIdx = 0;
            QFontMetrics actFm(Scale::font(th.fontList, false));
            int lineH = qMax(Scale::px(22), actFm.height() + Scale::px(6));
            int maxLines = qMax(1, area.height() / lineH);
            int maxStart = qMax(0, lrcLines_.size() - maxLines);
            int start = qBound(0, activeIdx - maxLines / 2, maxStart);
            int end = qMin(lrcLines_.size() - 1, start + maxLines - 1);
            int blockH = (end - start + 1) * lineH;
            int ly = area.top() + qMax(0, (area.height() - blockH) / 2);
            rebuildLyricElide(area.width());
            p.save();
            p.setClipRect(area);
            for (int i = start; i <= end; ++i) {
                bool act = (i == activeIdx);
                p.setFont(Scale::font(act ? th.fontList : th.fontSub, act));
                p.setPen(act ? th.accent : th.textDim);
                p.drawText(QRect(area.left(), ly, area.width(), lineH), Qt::AlignCenter, lrcElide_[i]);
                ly += lineH;
            }
            p.restore();
        }
    } else {
        int covReq = qMax(64, coverRect_.width() - 4);
        p.drawPixmap(coverRect_.adjusted(2, 2, -2, -2),
                     CoverCache::instance().getPixmap(qt.albumKey.isEmpty() ? QLatin1String("default") : qt.albumKey, covReq));
    }

    // Status badges (HW decode, Calibration, DRE suggestion) — cached string.
    Settings &st = Settings::instance();
    rebuildBadgeCache();
    if (!badgeCache_.isEmpty() && !badgeRect_.isNull()) {
        p.setFont(Scale::font(th.fontCaption, true));
        p.setPen(th.accent);
        p.drawText(badgeRect_, Qt::AlignVCenter | Qt::AlignLeft, badgeCache_);
    }

    // Transport buttons
    bool isPlaying = (engine_ && engine_->state() == AudioEngine::Playing);
    struct TBtn { QRect r; Icons::Id ic; bool primary; int id; };
    TBtn tbtns[3] = {
        { btnPrev_, Icons::Prev, false, 1 },
        { btnPlay_, isPlaying ? Icons::Pause : Icons::Play, true, 2 },
        { btnNext_, Icons::Next, false, 3 }
    };
    for (int i = 0; i < 3; ++i) {
        const TBtn &b = tbtns[i];
        p.setPen(b.primary ? th.accent : th.border);
        p.setBrush(pressedId_ == b.id ? th.panelPressed : (b.primary ? th.accent : th.panel));
        if (rad > 0) p.drawRoundedRect(b.r, rad, rad);
        else p.drawRect(b.r);
        int icSz = qMin(b.r.height(), b.r.width()) * 52 / 100;
        QRect icR(b.r.center().x() - icSz / 2, b.r.center().y() - icSz / 2, icSz, icSz);
        Icons::draw(&p, b.ic, icR, b.primary ? th.accentText : th.text);
    }

    // Utility buttons: Mode, Fav, Queue, Effects, PocketLock
    Icons::Id modeIc = Icons::Sequential;
    if (st.playbackMode == 1) modeIc = Icons::RepeatAll;
    else if (st.playbackMode == 2) modeIc = Icons::RepeatOne;
    else if (st.playbackMode == 3) modeIc = Icons::Shuffle;

    Icons::Id uIcons[5] = {
        modeIc,
        favorite_ ? Icons::FavoriteFilled : Icons::Favorite,
        Icons::Queue,
        Icons::Eq,
        Icons::Lock
    };
    bool uActive[5] = {
        st.playbackMode != 0,
        favorite_,
        false,
        st.dspMaster && !(hasTrack && engine_->isHardwarePath()),
        false
    };
    for (int i = 0; i < 5; ++i) {
        const QRect &r = utilRects_[i];
        p.setPen(uActive[i] ? th.accent : th.border);
        p.setBrush(pressedId_ == (10 + i) ? th.panelPressed : th.panel);
        if (rad > 0) p.drawRoundedRect(r, rad, rad);
        else p.drawRect(r);
        int icSz = qMin(r.width(), r.height()) * 48 / 100;
        QRect icR(r.center().x() - icSz / 2, r.center().y() - icSz / 2, icSz, icSz);
        Icons::draw(&p, uIcons[i], icR, uActive[i] ? th.accent : th.text);
    }
}

void NowPlayingPage::mousePressEvent(QMouseEvent *e) {
    pressedId_ = 0;
    if (btnPrev_.contains(e->pos())) pressedId_ = 1;
    else if (btnPlay_.contains(e->pos())) pressedId_ = 2;
    else if (btnNext_.contains(e->pos())) pressedId_ = 3;
    else if (lyricsToggleRect_.contains(e->pos())) pressedId_ = 20;
    else if (!badgeRect_.isNull() && badgeRect_.contains(e->pos())) pressedId_ = 21;
    else {
        for (int i = 0; i < 5; ++i) {
            if (utilRects_[i].contains(e->pos())) { pressedId_ = 10 + i; break; }
        }
    }
    update();
}

void NowPlayingPage::mouseReleaseEvent(QMouseEvent *e) {
    int pid = pressedId_;
    pressedId_ = 0;
    update();

    if (pid == 1 && btnPrev_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        if (engine_) engine_->prev();
    } else if (pid == 2 && btnPlay_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Confirm);
        if (engine_) engine_->togglePlayPause();
    } else if (pid == 3 && btnNext_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        if (engine_) engine_->next();
    } else if (pid == 20 && lyricsToggleRect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        showLyrics_ = !showLyrics_;
        update();
    } else if (pid == 21 && badgeRect_.contains(e->pos())) {
        if (engine_ && !engine_->isHardwarePath() && Settings::instance().dreLevel == 0 && engine_->bitrateKbps() <= 160) {
            Settings::instance().dreLevel = 1;
            Settings::instance().saveSoon(800);
            engine_->notifyDspChanged();
            update();
        }
    } else if (pid == 10 && utilRects_[0].contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Toggle);
        int nm = (Settings::instance().playbackMode + 1) % 4;
        if (engine_) engine_->setPlaybackMode((AudioEngine::PlaybackMode)nm);
        else { Settings::instance().playbackMode = nm; Settings::instance().saveSoon(800); }
        update();
    } else if (pid == 11 && utilRects_[1].contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Toggle);
        if (lib_ && engine_ && engine_->queueIndex() >= 0) {
            QueueTrack qt = engine_->currentTrack();
            int idx = lib_->findTrack(qt.path, qt.cueStartMs);
            if (idx >= 0) lib_->toggleFavorite(idx);
        }
    } else if (pid == 12 && utilRects_[2].contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit openQueueRequested();
    } else if (pid == 13 && utilRects_[3].contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit openEffectsRequested();
    } else if (pid == 14 && utilRects_[4].contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Confirm);
        emit openPocketLockRequested();
    }
}

} // namespace cr
