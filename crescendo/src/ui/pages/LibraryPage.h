#ifndef CRESCENDO_UI_PAGES_LIBRARYPAGE_H
#define CRESCENDO_UI_PAGES_LIBRARYPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/TabStrip.h"
#include "ui/widgets/TouchList.h"
#include "library/LibraryIndex.h"
#include "library/Scanner.h"
#include "audio/AudioEngine.h"

namespace cr {

class AlbumGridWidget : public QWidget {
    Q_OBJECT
public:
    explicit AlbumGridWidget(QWidget *parent = 0);

    void setAlbums(const QVector<AlbumGroup> &albums);
    void setEmptyText(const QString &text);
    void collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void albumSelected(const QString &albumKey);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseMoveEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void wheelEvent(QWheelEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    int cols() const;
    int cellW() const;
    int cellH() const;
    int maxScroll() const;
    QRect cellRect(int index) const;
    int indexAt(const QPoint &pt) const;

    QVector<AlbumGroup> albums_;
    QString emptyText_;
    int scrollY_;
    int pressedIdx_;
    int pressY_;
    int dragStartScroll_;
    bool dragged_;
};

class LibraryPage : public Page {
    Q_OBJECT
public:
    enum TabId {
        TabSongs = 0,
        TabAlbums,
        TabArtists,
        TabFolders,
        TabPlaylists
    };

    LibraryPage(LibraryIndex *lib, LibraryScanner *scanner, AudioEngine *engine,
                int initialTab = TabSongs, QWidget *parent = 0);

    QString pageId() const { return QLatin1String("library"); }
    QString breadcrumb() const;
    void relayout();
    void onShown();
    void setCurrentTab(int tab);

signals:
    void playTracksRequested(const QVector<TrackInfo> &tracks, int startIndex);
    void trackMenuRequested(const TrackInfo &track);
    void openAlbumRequested(const QString &albumKey);
    void openArtistRequested(const QString &artistName);
    void openFolderRequested(const QString &folderPath);
    void openSmartPlaylistRequested(int mode);
    void openCustomPlaylistRequested(const QString &name);
    void openGenresRequested();
    void openYearsRequested();
    void openCoverFlowRequested();
    void scanRequested();
    void newPlaylistRequested();
    void importM3uRequested();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private slots:
    void onTabSelected(int tab);
    void onListActivated(int index);
    void onListLongPressed(int index);
    void onListRightAction(int index);
    void onScanProgress(int scanned, int total, const QString &file);
    void onScanStarted();
    void onScanFinished(bool canceled, int count);
    void onStatsChanged();
    void onEngineTrackChanged(int);
    void refreshCurrentTab();

private:
    LibraryIndex *lib_;
    LibraryScanner *scanner_;
    AudioEngine *engine_;

    TabStrip *tabs_;
    TouchList *list_;
    AlbumGridWidget *grid_;

    int curTab_;
    LibraryIndex::SortField sortField_;

    // Cached current data for active tab
    QVector<TrackInfo> songCache_;
    QVector<ArtistGroup> artistCache_;
    QVector<CategoryGroup> folderCache_;
    QStringList customPlaylistCache_;

    // Action bar rects
    QRect barRect_;
    QRect btn1Rect_;
    QRect btn2Rect_;
    QRect btn3Rect_;
    int pressedBarBtn_;

    // Scan progress state
    int scanDone_;
    int scanTotal_;
    QString scanFile_;
    bool dirtyWhileHidden_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_LIBRARYPAGE_H
