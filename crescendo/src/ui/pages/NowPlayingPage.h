#ifndef CRESCENDO_UI_PAGES_NOWPLAYINGPAGE_H
#define CRESCENDO_UI_PAGES_NOWPLAYINGPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/Slider.h"
#include "audio/AudioEngine.h"
#include "library/LibraryIndex.h"
#include "library/Lrc.h"

namespace cr {

class NowPlayingPage : public Page {
    Q_OBJECT
public:
    NowPlayingPage(AudioEngine *engine, LibraryIndex *lib, QWidget *parent = 0);

    QString pageId() const { return QLatin1String("now_playing"); }
    QString breadcrumb() const;
    bool showsMiniPlayer() const { return false; }
    void relayout();
    void onShown();

signals:
    void openEffectsRequested();
    void openQueueRequested();
    void openPocketLockRequested();
    void sleepCycleRequested();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private slots:
    void onStateChanged(int state);
    void onTrackChanged(int index);
    void onPositionChanged(qint64 ms);
    void onDurationChanged(qint64 ms);
    void onVolumeChanged(int level, bool muted, bool showOverlay);
    void onSeekMoved(int val);
    void onSeekReleased(int val);
    void onVolMoved(int val);
    void onStatsChanged();

private:
    void syncAll();
    void loadLyricsForCurrent();
    void updateFavoriteState();
    // Paint-time string caches (see paintEvent). Rebuilt only when their
    // inputs change so the frequently repainted page does no per-frame
    // QString::arg / fromUtf8 / elide work.
    void rebuildMetaCache();
    void rebuildBadgeCache();
    void rebuildLyricElide(int width);
    void invalidateEngineCaches();

    AudioEngine *engine_;
    LibraryIndex *lib_;

    Slider *seekSlider_;
    Slider *volSlider_;

    bool showLyrics_;
    bool favorite_;
    QVector<LrcLine> lrcLines_;
    QString loadedLrcPath_;
    qint64 seekPreviewMs_;
    qint64 lastPosSec_;
    int lastLyricIdx_;

    QRect coverRect_;
    QRect titleRect_;
    QRect artistRect_;
    QRect metaRect_;
    QRect lyricsToggleRect_;
    QRect badgeRect_;

    QString metaCache_;        // codec · Hz · bit · kbps, per track
    QString badgeCache_;       // "HW" / "DRE n" / "CAL" / "Spatial", per settings
    int metaTrackIdx_;          // queue index the meta cache was built for
    int metaHwPath_;           // -1 unknown, 0 SW, 1 HW (when meta was built)
    QVector<QString> lrcElide_; // elided lyric lines for the current width
    int lrcElideW_;
    int lrcElideFontPx_;

    // Transport: Prev, Play, Next
    QRect btnPrev_;
    QRect btnPlay_;
    QRect btnNext_;

    // Utility row: Mode, Fav, Queue, Effects, Lock
    QRect utilRects_[5];
    int pressedId_; // 1..3=transport, 10..14=util, 20=lyricsToggle, 21=dreSuggest
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_NOWPLAYINGPAGE_H
