#include "ui/AppController.h"
#include "ui/widgets/AppShell.h"
#include "ui/widgets/ContextMenu.h"
#include "ui/widgets/ModalDialog.h"
#include "analysis/Mood.h"
#include "ui/pages/AnalyzePage.h"
#include "ui/pages/MoodMapPage.h"
#include "ui/pages/HomePage.h"
#include "ui/pages/LibraryPage.h"
#include "ui/pages/TrackCollectionPage.h"
#include "ui/pages/BucketListPage.h"
#include "ui/pages/NowPlayingPage.h"
#include "ui/pages/QueuePage.h"
#include "ui/pages/EffectsDrawer.h"
#include "ui/pages/SearchPage.h"
#include "ui/pages/CoverFlowPage.h"
#include "ui/pages/SettingsPage.h"
#include "audio/AudioEngine.h"
#include "audio/DecoderFactory.h"
#include "library/LibraryIndex.h"
#include "library/Scanner.h"
#include "library/CoverCache.h"
#include "library/M3u.h"
#include "platform/VolumeKeys.h"
#include "core/AppStrings.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/Settings.h"
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QTime>

namespace cr {

enum CtxActionId {
    CtxPlayNext = 1,
    CtxAddQueue,
    CtxAddPlaylist,
    CtxToggleFav,
    CtxViewAlbum,
    CtxFileInfo,
    CtxDeleteFile,
    CtxPickCalibBase = 1000,
    CtxPickM3uBase = 2000,
    CtxPickPlaylistBase = 3000
};

enum DialogTag {
    DlgNewPlaylist = 10,
    DlgRenamePlaylist,
    DlgDeleteTrack,
    DlgDeletePlaylist,
    DlgSavePreset,
    DlgAnalyzeAsk,
    DlgAnalyzeDone
};

AppController::AppController(AppShell *shell, bool useNullAudio, QObject *parent)
    : QObject(parent),
      shell_(shell),
      library_(new LibraryIndex(this)),
      scanner_(new LibraryScanner(library_, this)),
      engine_(new AudioEngine(useNullAudio, useNullAudio, this)),
      resumeAfterAnalysis_(false) {
    shell_->setAudioContext(engine_, library_);
    shell_->idleOverlay()->setEngine(engine_);

    connect(shell_, SIGNAL(requestOpenNowPlaying()), this, SLOT(openNowPlaying()));
    connect(shell_, SIGNAL(requestOpenSearch()), this, SLOT(openSearch()));
    connect(shell_, SIGNAL(requestPlayPause()), this, SLOT(togglePlayPause()));
    connect(shell_, SIGNAL(requestExitApp()), this, SLOT(onExitApp()));
    connect(shell_, SIGNAL(requestBackgroundPlay()), this, SLOT(onBackgroundPlay()));

    connect(shell_->contextMenu(), SIGNAL(actionTriggered(int)), this, SLOT(onContextAction(int)));
    connect(shell_->modalDialog(), SIGNAL(buttonClicked(int,int)), this, SLOT(onModalChoice(int,int)));
    connect(shell_->modalDialog(), SIGNAL(inputConfirmed(int,QString)), this, SLOT(onModalInput(int,QString)));

    connect(engine_, SIGNAL(stateChanged(int)), this, SLOT(onEngineStateChanged(int)));
    connect(engine_, SIGNAL(bufferingChanged(bool)), this, SLOT(onEngineBuffering(bool)));
    connect(engine_, SIGNAL(trackChanged(int)), this, SLOT(onEngineTrackChanged(int)));
    connect(engine_, SIGNAL(trackCompleted(QString)), this, SLOT(onEngineTrackCompleted(QString)));
    connect(engine_, SIGNAL(errorMessage(QString)), this, SLOT(onEngineError(QString)));

    connect(scanner_, SIGNAL(scanFinished(bool,int)), this, SLOT(onScanFinished(bool,int)));
}

AppController::~AppController() {
    if (scanner_ && scanner_->isScanning()) {
        scanner_->cancelScan();
        scanner_->wait(2000);
    }
    if (engine_) engine_->saveSessionNow();
    if (library_) {
        library_->flushPendingStats();
        library_->save();
    }
    Settings::instance().flushPendingSave();
}

static QStringList effectiveMusicRoots() {
    if (!Paths::musicDirOverride().isEmpty()) {
        return QStringList() << Paths::musicDirOverride();
    }
#ifdef __SYMBIAN32__
    if (Settings::instance().scanWholeCard && QDir(QLatin1String("E:/")).exists()) {
        return QStringList() << QLatin1String("E:/");
    }
#endif
    QStringList roots = Settings::instance().scanRoots;
    if (roots.isEmpty() || (roots.size() == 1 && roots[0] == QLatin1String("E:/"))) {
        return Paths::defaultMusicRoots();
    }
    return roots;
}

void AppController::initialize(bool autoScanIfEmpty) {
    library_->load();
    MoodStore::instance().load();
    Log::info(QString::fromLatin1("startup: library=%1 mood=%2")
                  .arg(library_->trackCount()).arg(MoodStore::instance().count()));

    if (Settings::instance().resumeOnStart) {
        engine_->restoreSession();
    }
    syncMiniAndOverlays();

    if (autoScanIfEmpty && library_->trackCount() == 0) {
        QStringList roots = effectiveMusicRoots();
        bool anyExists = false;
        for (int i = 0; i < roots.size(); ++i) {
            if (QDir(roots[i]).exists()) { anyExists = true; break; }
        }
        if (anyExists) {
            startLibraryScan();
        }
    }
}

QueueTrack AppController::toQueueTrack(const TrackInfo &t) const {
    QueueTrack qt;
    qt.path = t.path;
    qt.title = t.displayTitle();
    qt.artist = t.displayArtist();
    qt.album = t.displayAlbum();
    qt.albumKey = t.albumKey;
    qt.cueStartMs = t.cueStartMs;
    qt.cueEndMs = t.cueEndMs;
    qt.replayGain = t.replayGain;
    qt.hasCustomRg = t.replayGain.hasTrack || t.replayGain.hasAlbum;
    return qt;
}

void AppController::syncMiniAndOverlays() {
    bool playing = (engine_->state() == AudioEngine::Playing);
    if (engine_->queueIndex() >= 0) {
        QueueTrack qt = engine_->currentTrack();
        QString key = qt.albumKey.isEmpty() ? QLatin1String("default") : qt.albumKey;
        shell_->miniPlayer()->setTrackInfo(qt.title, qt.artist, key, playing);
        shell_->miniPlayer()->setCoverPixmap(CoverCache::instance().getPixmap(key, shell_->miniPlayer()->coverSizePx()));
        shell_->pocketLock()->setTrackInfo(qt.title, qt.artist);
        shell_->idleOverlay()->setTrackPath(qt.path);
        shell_->idleOverlay()->setTrackInfo(qt.title, qt.artist, key);
    } else {
        shell_->miniPlayer()->setTrackInfo(trStr(Strings::NotPlaying), QString(), QString(), false);
        shell_->pocketLock()->setTrackInfo(trStr(Strings::NotPlaying), QString());
        shell_->idleOverlay()->setTrackPath(QString());
        shell_->idleOverlay()->setTrackInfo(trStr(Strings::NotPlaying), QString(), QString());
    }
}

void AppController::onEngineStateChanged(int) {
    syncMiniAndOverlays();
}

// Playback is the top priority: if the decoder ever runs dry the UI says so
// instead of silently glitching.
void AppController::onEngineBuffering(bool buffering) {
    if (buffering) {
        shell_->showToast(QString::fromUtf8("缓冲中…"), 1200);
    }
}

void AppController::onEngineTrackChanged(int idx) {
    if (idx >= 0) {
        QueueTrack qt = engine_->currentTrack();
        library_->recordStarted(qt.path, qt.cueStartMs);
    }
    syncMiniAndOverlays();
}

void AppController::onEngineTrackCompleted(const QString &path) {
    qint64 cueStart = (engine_->queueIndex() >= 0) ? engine_->currentTrack().cueStartMs : 0;
    library_->recordCompleted(path, cueStart);
}

void AppController::onEngineError(const QString &msg) {
    shell_->showToast(msg, 2400);
}

void AppController::onScanFinished(bool canceled, int count) {
    if (canceled) {
        shell_->showToast(QString::fromUtf8("已取消扫描"), 1600);
        return;
    }
    library_->replaceTracks(scanner_->results());
    library_->save();
    shell_->showToast(QString::fromLatin1("%1 (%2)").arg(trStr(Strings::NavLibrary)).arg(count), 1800);
    maybeAskForAnalysis();
}

void AppController::startLibraryScan() {
    if (scanner_->isScanning()) return;
    QStringList roots = effectiveMusicRoots();
    Log::info(QString::fromLatin1("scan: roots=[%1] wholeCard=%2")
                  .arg(roots.join(QLatin1String(", "))).arg(Settings::instance().scanWholeCard));
    scanner_->startScan(roots, Settings::instance().scanWholeCard);
}

void AppController::onHomeEntry(int id) {
    switch (id) {
        case HomePage::EntryLibrary: openLibrary(0); break;
        case HomePage::EntryNowPlaying: openNowPlaying(); break;
        case HomePage::EntrySearch: openSearch(); break;
        case HomePage::EntrySettings: openSettings(); break;
        case HomePage::EntryCoverFlow: openCoverFlow(); break;
        case HomePage::EntryMoodMap: openMoodMap(); break;
        case HomePage::EntryAnalyze: startAnalysis(); break;
        default: break;
    }
}

// ---- Mood analysis (spec sections 6/7/8/13) --------------------------------

QStringList AppController::pendingAnalysisPaths() const {
    QStringList out;
    QSet<QString> seen;
    for (int i = 0; i < library_->trackCount(); ++i) {
        const TrackInfo &t = library_->trackAt(i);
        if (t.cueStartMs > 0) continue;   // cue splits share their parent file
        if (seen.contains(t.path)) continue;
        QString ext = QFileInfo(t.path).suffix().toLower();
        if (!DecoderFactory::isSoftwareSupported(ext)) continue;
        if (MoodStore::instance().isFresh(t.path, t.fileSize, t.mtimeSec)) continue;
        seen.insert(t.path);
        out << t.path;
    }
    return out;
}

void AppController::maybeAskForAnalysis() {
    if (!Settings::instance().analysisAsk) return;
    MoodStore::instance().load();   // refresh: the scan may have added tracks

    QStringList pending = pendingAnalysisPaths();
    if (pending.isEmpty()) return;
    if (pending.size() < 1) return;

    QString msg = QString::fromUtf8("发现 %1 首曲目还没有分析数据。\n生成后可查看情绪地图并按情绪推荐 EQ。\n生成期间无法播放音乐。")
                      .arg(pending.size());
    QStringList btns;
    btns << QString::fromUtf8("立即生成") << QString::fromUtf8("以后再说");
    shell_->modalDialog()->showChoices(DlgAnalyzeAsk, QString::fromUtf8("生成分析数据"), msg, btns);
    shell_->raiseSystemOverlays();
}

void AppController::startAnalysis() {
    MoodStore::instance().load();
    QStringList pending = pendingAnalysisPaths();
    if (pending.isEmpty()) {
        shell_->showToast(QString::fromUtf8("没有待分析的曲目"), 1600);
        return;
    }

    // Pause playback but keep the session intact, and remember that we should
    // resume afterwards.
    resumeAfterAnalysis_ = (engine_->state() == AudioEngine::Playing);
    if (engine_->state() == AudioEngine::Playing) engine_->pause();

    AnalyzePage *p = new AnalyzePage(pending);
    // Queued: the page is deleted by navigateBack() in the slot, so the slot
    // must not run inside the page's own emit.
    connect(p, SIGNAL(analysisFinished(int,int,bool)), this,
            SLOT(onAnalysisFinished(int,int,bool)), Qt::QueuedConnection);
    shell_->navigateTo(p);
}

void AppController::onAnalysisFinished(int okCount, int failedCount, bool canceled) {
    shell_->navigateBack();
    QString msg = QString::fromUtf8("分析完成：成功 %1，失败 %2").arg(okCount).arg(failedCount);
    if (canceled) msg = QString::fromUtf8("已取消：完成 %1，失败 %2").arg(okCount).arg(failedCount);
    shell_->showToast(msg, 2600);
    if (resumeAfterAnalysis_) {
        resumeAfterAnalysis_ = false;
        engine_->play();
    }
}

void AppController::playMoodCluster(const QStringList &paths) {
    if (paths.isEmpty()) return;
    QVector<QueueTrack> q;
    q.reserve(paths.size());
    for (int i = 0; i < paths.size(); ++i) {
        int idx = library_->findTrack(paths[i], 0);
        if (idx >= 0) {
            q.append(toQueueTrack(library_->trackAt(idx)));
        } else {
            // The analysis record may outlive the library entry (file moved).
            QueueTrack qt;
            qt.path = paths[i];
            qt.title = QFileInfo(paths[i]).completeBaseName();
            q.append(qt);
        }
    }
    if (q.isEmpty()) return;
    // Everything in the tapped cell goes into the queue and starts shuffled.
    engine_->setPlaybackMode(AudioEngine::Shuffle);
    int start = (q.size() > 1) ? (qrand() % q.size()) : 0;
    engine_->setQueue(q, start, true);
    shell_->showToast(QString::fromUtf8("已加入 %1 首 · 随机播放").arg(q.size()), 1600);
    openNowPlaying();
}

void AppController::openMoodMap() {
    MoodMapPage *p = new MoodMapPage(library_);
    connect(p, SIGNAL(requestAnalyze()), this, SLOT(startAnalysis()));
    connect(p, SIGNAL(playClusterRequested(QStringList)), this, SLOT(playMoodCluster(QStringList)));
    shell_->navigateTo(p);
}

void AppController::openLibrary(int tab) {
    LibraryPage *p = new LibraryPage(library_, scanner_, engine_, tab);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    connect(p, SIGNAL(openAlbumRequested(QString)), this, SLOT(openAlbum(QString)));
    connect(p, SIGNAL(openArtistRequested(QString)), this, SLOT(openArtist(QString)));
    connect(p, SIGNAL(openFolderRequested(QString)), this, SLOT(openFolder(QString)));
    connect(p, SIGNAL(openSmartPlaylistRequested(int)), this, SLOT(openSmartPlaylist(int)));
    connect(p, SIGNAL(openCustomPlaylistRequested(QString)), this, SLOT(openCustomPlaylist(QString)));
    connect(p, SIGNAL(openGenresRequested()), this, SLOT(openGenresList()));
    connect(p, SIGNAL(openYearsRequested()), this, SLOT(openYearsList()));
    connect(p, SIGNAL(openCoverFlowRequested()), this, SLOT(openCoverFlow()));
    connect(p, SIGNAL(scanRequested()), this, SLOT(startLibraryScan()));
    connect(p, SIGNAL(newPlaylistRequested()), this, SLOT(onNewPlaylist()));
    connect(p, SIGNAL(importM3uRequested()), this, SLOT(onImportM3u()));
    shell_->navigateTo(p);
}

void AppController::openAlbum(const QString &albumKey) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, TrackCollectionPage::ModeAlbum, albumKey);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    shell_->navigateTo(p);
}

void AppController::openArtist(const QString &artistName) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, TrackCollectionPage::ModeArtist, artistName);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    shell_->navigateTo(p);
}

void AppController::openFolder(const QString &folderPath) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, TrackCollectionPage::ModeFolder, folderPath);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    shell_->navigateTo(p);
}

void AppController::openGenre(const QString &genre) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, TrackCollectionPage::ModeGenre, genre);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    shell_->navigateTo(p);
}

void AppController::openYear(int year) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, TrackCollectionPage::ModeYear, QString::number(year), year);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    shell_->navigateTo(p);
}

void AppController::openSmartPlaylist(int mode) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, (TrackCollectionPage::Mode)mode, QString());
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    shell_->navigateTo(p);
}

void AppController::openCustomPlaylist(const QString &name) {
    TrackCollectionPage *p = new TrackCollectionPage(library_, engine_, TrackCollectionPage::ModeCustomPlaylist, name);
    connect(p, SIGNAL(playTracksRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    connect(p, SIGNAL(renamePlaylistRequested(QString)), this, SLOT(onRenamePlaylist(QString)));
    connect(p, SIGNAL(exportPlaylistRequested(QString)), this, SLOT(onExportM3u(QString)));
    connect(p, SIGNAL(deletePlaylistRequested(QString)), this, SLOT(onDeletePlaylist(QString)));
    shell_->navigateTo(p);
}

void AppController::openGenresList() {
    BucketListPage *p = new BucketListPage(library_, BucketListPage::KindGenres);
    connect(p, SIGNAL(genreSelected(QString)), this, SLOT(openGenre(QString)));
    shell_->navigateTo(p);
}

void AppController::openYearsList() {
    BucketListPage *p = new BucketListPage(library_, BucketListPage::KindYears);
    connect(p, SIGNAL(yearSelected(int)), this, SLOT(openYear(int)));
    shell_->navigateTo(p);
}

void AppController::openNowPlaying() {
    if (shell_->navStack()->currentPage() &&
        shell_->navStack()->currentPage()->pageId() == QLatin1String("now_playing")) {
        return;
    }
    NowPlayingPage *p = new NowPlayingPage(engine_, library_);
    connect(p, SIGNAL(openEffectsRequested()), this, SLOT(openEffects()));
    connect(p, SIGNAL(openQueueRequested()), this, SLOT(openQueue()));
    connect(p, SIGNAL(openPocketLockRequested()), this, SLOT(openPocketLock()));
    shell_->navigateTo(p);
}

void AppController::openQueue() {
    shell_->navigateTo(new QueuePage(engine_));
}

void AppController::openEffects() {
    EffectsDrawer *p = new EffectsDrawer(engine_);
    connect(p, SIGNAL(importCalibrationRequested()), this, SLOT(onImportCalibration()));
    connect(p, SIGNAL(saveCustomPresetRequested()), shell_, SLOT(navigateBack())); // or toast below
    p->disconnect(shell_, SLOT(navigateBack()));
    connect(engine_, SIGNAL(trackChanged(int)), p, SLOT(onTrackChangedForSmartEq()));
    shell_->navigateTo(p);
}

void AppController::openPocketLock() {
    syncMiniAndOverlays();
    shell_->showPocketLock();
}

void AppController::openSearch() {
    if (shell_->navStack()->currentPage() &&
        shell_->navStack()->currentPage()->pageId() == QLatin1String("search")) {
        return;
    }
    SearchPage *p = new SearchPage(library_);
    connect(p, SIGNAL(playTrackRequested(QVector<TrackInfo>,int)), this, SLOT(playTracks(QVector<TrackInfo>,int)));
    connect(p, SIGNAL(trackMenuRequested(TrackInfo)), this, SLOT(showTrackContextMenu(TrackInfo)));
    connect(p, SIGNAL(openAlbumRequested(QString)), this, SLOT(openAlbum(QString)));
    connect(p, SIGNAL(openArtistRequested(QString)), this, SLOT(openArtist(QString)));
    shell_->navigateTo(p);
}

void AppController::openCoverFlow() {
    CoverFlowPage *p = new CoverFlowPage(library_);
    connect(p, SIGNAL(albumActivated(QString)), this, SLOT(openAlbum(QString)));
    shell_->navigateTo(p);
}

void AppController::openSettings() {
    SettingsPage *p = new SettingsPage();
    connect(p, SIGNAL(groupSelected(int)), this, SLOT(openSettingsGroup(int)));
    shell_->navigateTo(p);
}

void AppController::openSettingsGroup(int groupId) {
    SettingsSubPage *p = new SettingsSubPage((SettingsPage::GroupId)groupId);
    connect(p, SIGNAL(themeOrLayoutChanged()), shell_, SLOT(applyTheme()));
    connect(p, SIGNAL(orientationChanged()), shell_, SLOT(applyOrientation()));
    connect(p, SIGNAL(rescanRequested()), this, SLOT(startLibraryScan()));
    connect(p, SIGNAL(clearCoverCacheRequested()), this, SLOT(onClearCoverCache()));
    connect(p, SIGNAL(sleepTimerChanged(int)), this, SLOT(onSleepTimerChanged(int)));
    connect(p, SIGNAL(showLicensesRequested()), this, SLOT(onShowLicenses()));
    connect(p, SIGNAL(exportLogsRequested()), this, SLOT(onExportLogs()));
    connect(p, SIGNAL(runBenchmarkRequested()), this, SLOT(runDspBenchmark()));
    connect(p, SIGNAL(moodMapRequested()), this, SLOT(openMoodMap()));
    connect(p, SIGNAL(analyzeRequested()), this, SLOT(startAnalysis()));
    connect(p, SIGNAL(dspChangedRequested()), this, SLOT(onDspSettingsChanged()));
    connect(p, SIGNAL(scanDirsRequested()), this, SLOT(onShowScanDirs()));
    connect(p, SIGNAL(clearAnalysisRequested()), this, SLOT(onClearAnalysis()));
    shell_->navigateTo(p);
}

void AppController::togglePlayPause() {
    if (engine_->queue().isEmpty()) {
        if (library_->trackCount() > 0) {
            QVector<int> idxs = library_->allTrackIndices(LibraryIndex::SortTitle);
            QVector<TrackInfo> all;
            all.reserve(idxs.size());
            for (int i = 0; i < idxs.size(); ++i) all.append(library_->trackAt(idxs[i]));
            playTracks(all, 0);
            return;
        }
        shell_->showToast(trStr(Strings::NotPlaying), 1200);
        return;
    }
    engine_->togglePlayPause();
}

void AppController::playTracks(const QVector<TrackInfo> &tracks, int startIndex) {
    if (tracks.isEmpty()) return;
    QVector<QueueTrack> q;
    q.reserve(tracks.size());
    for (int i = 0; i < tracks.size(); ++i) {
        q.append(toQueueTrack(tracks[i]));
    }
    engine_->setQueue(q, qBound(0, startIndex, q.size() - 1), true);
}

void AppController::showTrackContextMenu(const TrackInfo &track) {
    ctxTrack_ = track;
    int tIdx = library_->findTrack(track.path, track.cueStartMs);
    bool fav = (tIdx >= 0) ? library_->trackAt(tIdx).favorite : track.favorite;

    QVector<ContextAction> acts;
    acts << ContextAction(CtxPlayNext, trStr(Strings::CtxPlayNext), Icons::Next)
         << ContextAction(CtxAddQueue, trStr(Strings::CtxAddQueue), Icons::Queue)
         << ContextAction(CtxAddPlaylist, trStr(Strings::CtxAddPlaylist), Icons::Playlist)
         << ContextAction(CtxToggleFav, trStr(fav ? Strings::CtxUnfavorite : Strings::CtxFavorite), Icons::Favorite)
         << ContextAction(CtxViewAlbum, trStr(Strings::CtxViewAlbum), Icons::Album)
         << ContextAction(CtxFileInfo, trStr(Strings::CtxFileInfo), Icons::Info)
         << ContextAction(CtxDeleteFile, trStr(Strings::CtxDeleteFile), Icons::Trash, true);
    shell_->contextMenu()->open(track.displayTitle(), acts);
    shell_->volumeOverlay()->raise();
}

void AppController::onContextAction(int actionId) {
    if (actionId == CtxPlayNext) {
        engine_->insertNext(toQueueTrack(ctxTrack_));
        shell_->showToast(trStr(Strings::CtxPlayNext), 1200);
    } else if (actionId == CtxAddQueue) {
        engine_->enqueue(toQueueTrack(ctxTrack_));
        shell_->showToast(trStr(Strings::CtxAddQueue), 1200);
    } else if (actionId == CtxToggleFav) {
        int idx = library_->findTrack(ctxTrack_.path, ctxTrack_.cueStartMs);
        if (idx >= 0) library_->toggleFavorite(idx);
    } else if (actionId == CtxViewAlbum) {
        if (!ctxTrack_.albumKey.isEmpty()) openAlbum(ctxTrack_.albumKey);
    } else if (actionId == CtxFileInfo) {
        QStringList info;
        info << (QLatin1String("Title: ") + ctxTrack_.displayTitle());
        info << (QLatin1String("Artist: ") + ctxTrack_.displayArtist());
        info << (QLatin1String("Album: ") + ctxTrack_.displayAlbum());
        info << QString::fromLatin1("Format: %1 %2Hz %3bit %4kbps")
            .arg(ctxTrack_.codecName).arg(ctxTrack_.sampleRate).arg(ctxTrack_.bitsPerSample).arg(ctxTrack_.bitrateKbps);
        info << (QLatin1String("Path: ") + ctxTrack_.path);
        shell_->modalDialog()->showInfo(trStr(Strings::CtxFileInfo), info);
    } else if (actionId == CtxDeleteFile) {
        QStringList btns; btns << trStr(Strings::Yes) << trStr(Strings::No);
        shell_->modalDialog()->showChoices(DlgDeleteTrack, trStr(Strings::CtxDeleteFile),
                                           trStr(Strings::ConfirmDelete) + QLatin1String("\n") + ctxTrack_.fileName, btns);
    } else if (actionId == CtxAddPlaylist) {
        playlistChoices_ = library_->playlistNames();
        if (playlistChoices_.isEmpty()) {
            onNewPlaylist();
            return;
        }
        QVector<ContextAction> acts;
        for (int i = 0; i < playlistChoices_.size(); ++i) {
            acts << ContextAction(CtxPickPlaylistBase + i, playlistChoices_[i], Icons::Playlist);
        }
        shell_->contextMenu()->open(trStr(Strings::CtxAddPlaylist), acts);
    } else if (actionId >= CtxPickPlaylistBase && actionId < CtxPickPlaylistBase + playlistChoices_.size()) {
        QString plName = playlistChoices_[actionId - CtxPickPlaylistBase];
        int tIdx = library_->findTrack(ctxTrack_.path, ctxTrack_.cueStartMs);
        if (tIdx >= 0) {
            library_->addToPlaylist(plName, tIdx);
            shell_->showToast(plName, 1200);
        }
    } else if (actionId >= CtxPickCalibBase && actionId < CtxPickCalibBase + calibCandidates_.size()) {
        QString path = calibCandidates_[actionId - CtxPickCalibBase];
        EffectsDrawer *fx = qobject_cast<EffectsDrawer*>(shell_->navStack()->currentPage());
        if (fx) fx->applyCalibrationPath(path);
        else {
            Settings::instance().calibrationPath = path;
            Settings::instance().calibrationEnabled = true;
            Settings::instance().save();
            engine_->notifyDspChanged();
        }
        shell_->showToast(QFileInfo(path).fileName(), 1600);
    } else if (actionId >= CtxPickM3uBase && actionId < CtxPickM3uBase + m3uCandidates_.size()) {
        QString path = m3uCandidates_[actionId - CtxPickM3uBase];
        if (library_->importM3uPlaylist(path)) {
            shell_->showToast(QFileInfo(path).fileName(), 1600);
        } else {
            shell_->showToast(trStr(Strings::NoResults), 1400);
        }
    }
}

void AppController::onModalChoice(int tag, int buttonIndex) {
    if (tag == DlgDeleteTrack && buttonIndex == 0) {
        int idx = library_->findTrack(ctxTrack_.path, ctxTrack_.cueStartMs);
        if (idx >= 0 && library_->deleteTrackFile(idx)) {
            shell_->showToast(trStr(Strings::Ok), 1200);
        }
    } else if (tag == DlgAnalyzeAsk) {
        if (buttonIndex == 0) startAnalysis();
    } else if (tag == DlgDeletePlaylist && buttonIndex == 0) {
        if (!pendingDeletePl_.isEmpty() && library_->deletePlaylist(pendingDeletePl_)) {
            shell_->navigateBack();
        }
    }
}

void AppController::onModalInput(int tag, const QString &text) {
    QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) return;
    if (tag == DlgNewPlaylist) {
        if (library_->createPlaylist(trimmed)) shell_->showToast(trimmed, 1200);
    } else if (tag == DlgRenamePlaylist && !pendingRenamePl_.isEmpty()) {
        if (library_->renamePlaylist(pendingRenamePl_, trimmed)) shell_->navigateBack();
    }
}

void AppController::onNewPlaylist() {
    shell_->modalDialog()->showInput(DlgNewPlaylist, trStr(Strings::NewPlaylist), QString(), QString());
}

void AppController::onRenamePlaylist(const QString &oldName) {
    pendingRenamePl_ = oldName;
    shell_->modalDialog()->showInput(DlgRenamePlaylist, trStr(Strings::CustomPlaylists), oldName, oldName);
}

void AppController::onDeletePlaylist(const QString &name) {
    pendingDeletePl_ = name;
    QStringList btns; btns << trStr(Strings::Yes) << trStr(Strings::No);
    shell_->modalDialog()->showChoices(DlgDeletePlaylist, trStr(Strings::CustomPlaylists), name, btns);
}

void AppController::onImportM3u() {
    m3uCandidates_.clear();
    QStringList roots = effectiveMusicRoots();
    roots << Paths::playlistsDir();
    QStringList filters; filters << QLatin1String("*.m3u") << QLatin1String("*.m3u8");
    for (int r = 0; r < roots.size(); ++r) {
        QFileInfoList fis = QDir(roots[r]).entryInfoList(filters, QDir::Files);
        for (int i = 0; i < fis.size(); ++i) m3uCandidates_.append(fis[i].absoluteFilePath());
    }
    if (m3uCandidates_.isEmpty()) {
        shell_->showToast(trStr(Strings::NoResults), 1500);
        return;
    }
    QVector<ContextAction> acts;
    for (int i = 0; i < m3uCandidates_.size(); ++i) {
        acts << ContextAction(CtxPickM3uBase + i, QFileInfo(m3uCandidates_[i]).fileName(), Icons::Playlist);
    }
    shell_->contextMenu()->open(trStr(Strings::ImportM3u), acts);
}

void AppController::onExportM3u(const QString &name) {
    QString dest = QDir(Paths::playlistsDir()).absoluteFilePath(name + QLatin1String("_export.m3u8"));
    if (library_->exportM3uPlaylist(name, dest)) {
        shell_->showToast(dest, 1800);
    }
}

void AppController::onImportCalibration() {
    calibCandidates_.clear();
    QStringList dirs;
    dirs << Paths::calibrationDir();
    QStringList filters; filters << QLatin1String("*.ceq") << QLatin1String("*.txt") << QLatin1String("*.peace");
    for (int d = 0; d < dirs.size(); ++d) {
        QFileInfoList fis = QDir(dirs[d]).entryInfoList(filters, QDir::Files);
        for (int i = 0; i < fis.size(); ++i) calibCandidates_.append(fis[i].absoluteFilePath());
    }
    if (calibCandidates_.isEmpty()) {
        shell_->showToast(Paths::calibrationDir() + QLatin1String(": ") + trStr(Strings::NoResults), 2000);
        return;
    }
    QVector<ContextAction> acts;
    for (int i = 0; i < calibCandidates_.size(); ++i) {
        acts << ContextAction(CtxPickCalibBase + i, QFileInfo(calibCandidates_[i]).fileName(), Icons::Calibration);
    }
    shell_->contextMenu()->open(trStr(Strings::CalibrationImport), acts);
}

void AppController::onClearCoverCache() {
    CoverCache::instance().clearAll();
    shell_->showToast(trStr(Strings::Ok), 1200);
}

void AppController::onShowLicenses() {
    QStringList lines;
    lines << QLatin1String("Crescendo v2.0.0 - Symbian S60 5th Music Player")
          << QLatin1String("- Qt 4.7.3 (LGPL v2.1)")
          << QLatin1String("- libmad 0.15.1b (GPL v2)")
          << QLatin1String("- dr_flac (Public Domain / MIT-0)")
          << QLatin1String("- speexdsp resampler (BSD 3-Clause)")
          << QLatin1String("- AutoEq sample curves (MIT)");
    shell_->modalDialog()->showInfo(trStr(Strings::SetLicenses), lines);
}

void AppController::onExportLogs() {
    QString dir = Paths::logExportDir();
    QDir d(dir);
    if (!d.exists()) d.mkpath(QLatin1String("."));

    // Detailed diagnostics report, written alongside the raw log files.
    Settings &st = Settings::instance();
    QString stamp = QDateTime::currentDateTime().toString(QLatin1String("yyyyMMdd_hhmmss"));
    QStringList r;
    r << QLatin1String("Crescendo v2.0.0 diagnostics");
    r << QString::fromLatin1("Generated: %1").arg(QDateTime::currentDateTime().toString(QLatin1String("yyyy-MM-dd hh:mm:ss")));
    r << QString::fromLatin1("Data dir: %1").arg(Paths::dataDir());
    r << QString::fromLatin1("Log dir: %1").arg(Paths::logsDir());
    r << QLatin1String("");
    r << QLatin1String("[Settings]");
    r << QString::fromLatin1("  theme=%1 dark=%2 fontScale=%3 perfMode=%4 idleAnim=%5")
            .arg((int)st.theme).arg(st.darkMode).arg((int)st.fontScale).arg(st.performanceMode).arg(st.idleAnimation);
    r << QString::fromLatin1("  gapless=%1 replayGain=%2 crossfade=%3 resume=%4 hwMp3=%5")
            .arg(st.gapless).arg((int)st.replayGain).arg(st.crossfadeSec).arg(st.resumeOnStart).arg(st.hwMp3Decode);
    r << QString::fromLatin1("  dspMaster=%1 eqMode=%2 dre=%3 hrtf=%4 calib=%5")
            .arg(st.dspMaster).arg((int)st.eqMode).arg(st.dreLevel).arg((int)st.hrtfPreset).arg(st.calibrationEnabled);
    r << QString::fromLatin1("  vibra=%1 volume=%2 step=%3 headsetNext=%4")
            .arg((int)st.vibraLevel).arg(st.volume).arg(st.volumeStep).arg(st.headsetDoubleClickNext);
    r << QString::fromLatin1("  analysisAsk=%1 autoEq=%2 orient=%3 lang=%4")
            .arg(st.analysisAsk).arg(st.analysisAutoEq).arg((int)st.orientMode).arg((int)st.language);
    r << QLatin1String("");
    r << QLatin1String("[Library]");
    r << QString::fromLatin1("  tracks=%1 playlists=%2").arg(library_->trackCount()).arg(library_->playlistNames().size());
    r << QString::fromLatin1("  scanRoots=%1").arg(st.scanRoots.join(QLatin1String(", ")));
    r << QString::fromLatin1("  scanWholeCard=%1").arg(st.scanWholeCard);
    r << QLatin1String("");
    r << QLatin1String("[Mood analysis]");
    r << QString::fromLatin1("  records=%1").arg(MoodStore::instance().count());
    r << QLatin1String("");
    r << QLatin1String("[Audio engine]");
    r << QString::fromLatin1("  state=%1 codec=%2 sr=%3Hz kbps=%4")
            .arg((int)engine_->state()).arg(engine_->codecName()).arg(engine_->sampleRate()).arg(engine_->bitrateKbps());
    r << QString::fromLatin1("  position=%1/%2 ms buffered=%3 ms underruns=%4")
            .arg(engine_->positionMs()).arg(engine_->durationMs()).arg(engine_->bufferedMs()).arg(engine_->underrunCount());
    r << QString::fromLatin1("  queue=%1 index=%2 path=%3")
            .arg(engine_->queue().size()).arg(engine_->queueIndex())
            .arg(engine_->isHardwarePath() ? QLatin1String("hardware(MMF)") : QLatin1String("software"));
    r << QLatin1String("");

    QFile rf(d.absoluteFilePath(QString::fromLatin1("diagnostics_%1.txt").arg(stamp)));
    if (rf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        rf.write(r.join(QLatin1String("\n")).toUtf8());
        rf.close();
    }

    QString err;
    bool ok = Log::exportLogs(dir, &err);
    Log::info(QLatin1String("logs exported to ") + dir);
    shell_->showToast(ok ? (dir + QString::fromUtf8("（含诊断报告）")) : (err.isEmpty() ? QLatin1String("导出失败") : err), 2400);
}

void AppController::onShowScanDirs() {
    QStringList roots = effectiveMusicRoots();
    QStringList lines;
    lines << QString::fromUtf8("当前扫描目录：");
    for (int i = 0; i < roots.size(); ++i) lines << (QLatin1String("  ") + roots[i]);
    lines << QLatin1String("");
    lines << QString::fromUtf8("整卡扫描：%1").arg(Settings::instance().scanWholeCard
                                                   ? QString::fromUtf8("开") : QString::fromUtf8("关"));
    lines << QString::fromUtf8("卡上的音乐会被自动识别（按标签与扩展名）。");
    shell_->modalDialog()->showInfo(QString::fromUtf8("扫描目录"), lines);
}

void AppController::onClearAnalysis() {
    MoodStore::instance().clear();
    shell_->showToast(QString::fromUtf8("已清空情绪分析数据"), 1800);
    Log::info(QLatin1String("analysis data cleared by user"));
}

void AppController::onDspSettingsChanged() {
    if (engine_) engine_->notifyDspChanged();
}

void AppController::onSleepTimerChanged(int minutes) {
    engine_->setSleepTimer(minutes);
    shell_->showToast(minutes == 0 ? trStr(Strings::SleepOff)
                                   : (minutes < 0 ? trStr(Strings::SleepAfterTrack)
                                                  : QString::fromLatin1("%1 min").arg(minutes)),
                      1400);
}

void AppController::onMediaCommand(int action) {
    switch (action) {
        case VolumeKeys::ActionPlayPause: togglePlayPause(); break;
        case VolumeKeys::ActionPlay: engine_->play(); break;
        case VolumeKeys::ActionPause: engine_->pause(); break;
        case VolumeKeys::ActionStop: engine_->stop(); break;
        case VolumeKeys::ActionNext: engine_->next(true); break;
        case VolumeKeys::ActionPrev: engine_->prev(); break;
        case VolumeKeys::ActionFastForward:
            engine_->seekToMs(engine_->positionMs() + 10000);
            break;
        case VolumeKeys::ActionRewind:
            engine_->seekToMs(qMax((qint64)0, engine_->positionMs() - 10000));
            break;
        default: break;
    }
}

void AppController::onCallStarted() {
    engine_->onCallStarted();
}

void AppController::onCallEnded() {
    engine_->onCallEnded();
}

static void configureBenchChain(DspChain &chain) {
    chain.setSampleRate(44100);
    chain.setMasterEnabled(true);
    chain.setEqMode(0);
    static const int kBands[7] = { 4, 2, 0, -1, 2, 3, 2 };
    chain.graphicEq().setAllGains(kBands);
    chain.dre().setLevel(2);
    chain.hrtf().configure(2, 68, 40, 26); // Room spatial
}

void AppController::runDspBenchmark() {
    // Runs 10 seconds (441000 frames) of synthetic stereo PCM24 through full active DspChain
    const int totalFrames = 441000;
    const int chunkFrames = 2048;
    QVector<qint32> inBuf(chunkFrames * 2);
    QVector<qint16> outBuf(chunkFrames * 2);
    for (int i = 0; i < chunkFrames * 2; ++i) {
        inBuf[i] = ((i * 19937) % 1000000) - 500000;
    }

    DspChain chain;
    configureBenchChain(chain);

    QTime t;
    t.start();
    int done = 0;
    while (done < totalFrames) {
        int n = qMin(chunkFrames, totalFrames - done);
        chain.processToInt16(inBuf.data(), n, outBuf.data());
        done += n;
    }
    int elapsedMs = qMax(1, t.elapsed());
    double cpuPct = (double)elapsedMs * 100.0 / 10000.0;

    QStringList lines;
    lines << QString::fromLatin1("10s @ 44.1kHz stereo full DSP benchmark")
          << QLatin1String("Pipeline: GEQ7 + DRE2 + HRTF(Room) + Limiter")
          << QString::fromLatin1("Elapsed: %1 ms").arg(elapsedMs)
          << QString::fromLatin1("Est. CPU load: %1 %").arg(cpuPct, 0, 'f', 2)
          << QLatin1String("Realtime budget: 10000 ms");
    shell_->modalDialog()->showInfo(trStr(Strings::SetPerfBench), lines);
}

void AppController::onExitApp() {
    engine_->saveSessionNow();
    library_->flushPendingStats();
    library_->save();
    Settings::instance().flushPendingSave();
    Settings::instance().save();
    qApp->quit();
}

void AppController::onBackgroundPlay() {
    shell_->showMinimized();
}

} // namespace cr
