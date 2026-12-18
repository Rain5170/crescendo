#ifndef CRESCENDO_UI_PAGES_TRACKCOLLECTIONPAGE_H
#define CRESCENDO_UI_PAGES_TRACKCOLLECTIONPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/TouchList.h"
#include "library/LibraryIndex.h"
#include "audio/AudioEngine.h"

namespace cr {

class TrackCollectionPage : public Page {
    Q_OBJECT
public:
    enum Mode {
        ModeAlbum = 0,
        ModeArtist,
        ModeFolder,
        ModeGenre,
        ModeYear,
        ModeFavorites,
        ModeRecent,
        ModeMostPlayed,
        ModeCustomPlaylist
    };

    TrackCollectionPage(LibraryIndex *lib, AudioEngine *engine, Mode mode,
                        const QString &key, int intKey = 0, QWidget *parent = 0);

    QString pageId() const;
    QString breadcrumb() const;
    void relayout();
    void onShown();

public slots:
    void refreshTracks();

signals:
    void playTracksRequested(const QVector<TrackInfo> &tracks, int startIndex);
    void trackMenuRequested(const TrackInfo &track);
    void renamePlaylistRequested(const QString &name);
    void exportPlaylistRequested(const QString &name);
    void deletePlaylistRequested(const QString &name);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private slots:
    void onItemActivated(int index);
    void onItemLongPressed(int index);
    void onRightAction(int index);
    void onMoveRequested(int fromIdx, int toIdx);
    void onEngineTrackChanged(int);
    void onStatsChanged();

private:
    LibraryIndex *lib_;
    AudioEngine *engine_;
    Mode mode_;
    QString key_;
    int intKey_;
    QString subtitle_;
    QString albumCoverKey_;
    QVector<int> trackIndices_;
    QVector<TrackInfo> tracks_;
    TouchList *list_;

    QRect headerRect_;
    QRect coverRect_;
    QRect playBtnRect_;
    QRect extra1BtnRect_;
    QRect extra2BtnRect_;
    QRect extra3BtnRect_;
    int pressedBtn_; // 1=play, 2=extra1, 3=extra2, 4=extra3
    bool reorder_;
    bool dirtyWhileHidden_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_TRACKCOLLECTIONPAGE_H
