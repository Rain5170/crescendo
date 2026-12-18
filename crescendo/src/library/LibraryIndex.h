#ifndef CRESCENDO_LIBRARY_LIBRARYINDEX_H
#define CRESCENDO_LIBRARY_LIBRARYINDEX_H

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include "library/Track.h"

class QTimer;

namespace cr {

struct AlbumGroup {
    QString album;
    QString artist;
    QString albumKey;
    int year;
    QVector<int> trackIndices;
    // Elided captions for the album grid, keyed on the cell text width so the
    // drag-scroll repaint does no per-frame text layout.
    mutable QString elAlbum;
    mutable QString elArtist;
    mutable int elW;
    mutable int elFontPx;

    AlbumGroup() : year(0), elW(-1), elFontPx(-1) {}
};

struct ArtistGroup {
    QString artist;
    QStringList albumKeys;
    QVector<int> trackIndices;
};

struct CategoryGroup {
    QString name;
    QString key;
    QVector<int> trackIndices;
};

struct SearchResults {
    QVector<int> byTitle;
    QVector<int> byArtist;
    QVector<int> byAlbum;
    QVector<int> byFileName;

    bool isEmpty() const {
        return byTitle.isEmpty() && byArtist.isEmpty() &&
               byAlbum.isEmpty() && byFileName.isEmpty();
    }
};

class LibraryIndex : public QObject {
    Q_OBJECT
public:
    enum SortField {
        SortTitle = 0,
        SortArtist,
        SortAlbum,
        SortDuration,
        SortAdded
    };

    explicit LibraryIndex(QObject *parent = 0);
    ~LibraryIndex();

    bool load();
    bool save() const;
    void flushPendingStats();
    void clear();

    void replaceTracks(const QVector<TrackInfo> &tracks);
    int trackCount() const { return tracks_.size(); }
    const TrackInfo &trackAt(int index) const { return tracks_[index]; }
    QVector<int> allTrackIndices(SortField sort = SortTitle) const;

    // Lookup existing track by path+cueStart for incremental scan
    int findTrack(const QString &path, qint64 cueStartMs = 0) const;

    // Classifications
    QVector<AlbumGroup> albums() const;
    QVector<ArtistGroup> artists() const;
    QVector<CategoryGroup> genres() const;
    QVector<CategoryGroup> years() const;
    QVector<CategoryGroup> folders() const;

    // System playlists
    QVector<int> favorites() const;
    QVector<int> recentPlayed(int limit = 150) const;
    QVector<int> mostPlayed(int limit = 150) const;

    // Search (instant substring match)
    SearchResults search(const QString &query) const;

    // Stats & favorites
    void toggleFavorite(int trackIndex);
    void setFavorite(int trackIndex, bool fav);
    void recordStarted(const QString &path, qint64 cueStartMs = 0);
    void recordCompleted(const QString &path, qint64 cueStartMs = 0);

    // Custom playlists (stored as .m3u8 under Paths::playlistsDir())
    QStringList playlistNames() const;
    bool createPlaylist(const QString &name);
    bool renamePlaylist(const QString &oldName, const QString &newName);
    bool deletePlaylist(const QString &name);
    QVector<int> playlistTracks(const QString &name) const;
    bool setPlaylistTracks(const QString &name, const QVector<int> &indices);
    bool addToPlaylist(const QString &name, int trackIndex);
    bool importM3uPlaylist(const QString &m3uPath);
    bool exportM3uPlaylist(const QString &name, const QString &destPath) const;

    bool deleteTrackFile(int trackIndex);

signals:
    void libraryChanged();
    void statsChanged();
    void playlistsChanged();

private slots:
    void onStatsSaveTimeout();

private:
    struct TrackStat {
        int playCount;
        qint64 lastPlayedSec;
        bool favorite;
        TrackStat() : playCount(0), lastPlayedSec(0), favorite(false) {}
    };
    struct SearchKey {
        QString title;
        QString artist;
        QString album;
        QString file;
    };

    static QString statKey(const QString &path, qint64 cueStartMs);
    QString playlistFile(const QString &name) const;
    void rebuildLookup();
    void invalidateDerivedCaches() const;
    void applyStatsToTracks();
    bool loadStats();
    bool saveStats() const;
    void scheduleStatsSave();

    QVector<TrackInfo> tracks_;
    QHash<QString, int> lookup_;
    QHash<QString, TrackStat> stats_;
    QVector<SearchKey> searchKeys_;

    mutable bool sortValid_[5];
    mutable QVector<int> cachedSorts_[5];
    mutable bool albumsValid_;
    mutable QVector<AlbumGroup> cachedAlbums_;
    mutable bool artistsValid_;
    mutable QVector<ArtistGroup> cachedArtists_;
    mutable bool genresValid_;
    mutable QVector<CategoryGroup> cachedGenres_;
    mutable bool yearsValid_;
    mutable QVector<CategoryGroup> cachedYears_;
    mutable bool foldersValid_;
    mutable QVector<CategoryGroup> cachedFolders_;
    QTimer *statsTimer_;
    mutable bool statsDirty_;
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_LIBRARYINDEX_H
