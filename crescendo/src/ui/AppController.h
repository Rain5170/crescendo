#ifndef CRESCENDO_UI_APPCONTROLLER_H
#define CRESCENDO_UI_APPCONTROLLER_H

#include <QObject>
#include <QStringList>
#include <QVector>
#include "library/Track.h"

namespace cr {

struct QueueTrack;
class AppShell;
class AudioEngine;
class LibraryIndex;
class LibraryScanner;
class HomePage;

class AppController : public QObject {
    Q_OBJECT
public:
    AppController(AppShell *shell, bool useNullAudio = false, QObject *parent = 0);
    ~AppController();

    void initialize(bool autoScanIfEmpty = true);

    AppShell *shell() const { return shell_; }
    AudioEngine *engine() const { return engine_; }
    LibraryIndex *library() const { return library_; }
    LibraryScanner *scanner() const { return scanner_; }

public slots:
    void onHomeEntry(int id);
    void openLibrary(int tab = 0);
    void openNowPlaying();
    void openSearch();
    void openSettings();
    void openSettingsGroup(int groupId);
    void openCoverFlow();
    void openMoodMap();
    void startAnalysis();
    void playMoodCluster(const QStringList &paths);
    void openQueue();
    void openEffects();
    void openPocketLock();
    void openAlbum(const QString &albumKey);
    void openArtist(const QString &artistName);
    void openFolder(const QString &folderPath);
    void openGenre(const QString &genre);
    void openYear(int year);
    void openSmartPlaylist(int mode);
    void openCustomPlaylist(const QString &name);
    void openGenresList();
    void openYearsList();

    void togglePlayPause();
    void startLibraryScan();
    void playTracks(const QVector<TrackInfo> &tracks, int startIndex);
    void showTrackContextMenu(const TrackInfo &track);

    void onMediaCommand(int action);
    void onCallStarted();
    void onCallEnded();
    void runDspBenchmark();

private slots:
    void onEngineStateChanged(int state);
    void onEngineBuffering(bool buffering);
    void onEngineTrackChanged(int idx);
    void onEngineTrackCompleted(const QString &path);
    void onEngineError(const QString &msg);
    void onScanFinished(bool canceled, int count);
    void onAnalysisFinished(int okCount, int failedCount, bool canceled);

    void onContextAction(int actionId);
    void onModalChoice(int tag, int buttonIndex);
    void onModalInput(int tag, const QString &text);

    void onNewPlaylist();
    void onRenamePlaylist(const QString &oldName);
    void onDeletePlaylist(const QString &name);
    void onImportM3u();
    void onExportM3u(const QString &name);
    void onImportCalibration();
    void onClearCoverCache();
    void onShowLicenses();
    void onExportLogs();
    void onSleepTimerChanged(int minutes);
    void onDspSettingsChanged();
    void onShowScanDirs();
    void onClearAnalysis();
    void onExitApp();
    void onBackgroundPlay();

private:
    QueueTrack toQueueTrack(const TrackInfo &t) const;
    void syncMiniAndOverlays();
    void maybeAskForAnalysis();
    QStringList pendingAnalysisPaths() const;

    AppShell *shell_;
    LibraryIndex *library_;
    LibraryScanner *scanner_;
    AudioEngine *engine_;

    bool resumeAfterAnalysis_;
    TrackInfo ctxTrack_;
    QString pendingRenamePl_;
    QString pendingDeletePl_;
    QStringList calibCandidates_;
    QStringList m3uCandidates_;
    QStringList playlistChoices_;
};

} // namespace cr

#endif // CRESCENDO_UI_APPCONTROLLER_H
