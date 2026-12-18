#include "library/LibraryIndex.h"
#include "library/M3u.h"
#include "core/Log.h"
#include "core/Paths.h"
#include <QBuffer>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <algorithm>

namespace cr {

static const quint32 kIdxMagic = 0x43524932; // 'CRI2'
static const quint32 kIdxVersion = 1;
static const quint32 kStatsMagic = 0x43525354; // 'CRST'
static const quint32 kStatsVersion = 1;

struct TrackSortCmp {
    const QVector<TrackInfo> &tr;
    LibraryIndex::SortField s;
    TrackSortCmp(const QVector<TrackInfo> &t, LibraryIndex::SortField sf) : tr(t), s(sf) {}
    bool operator()(int a, int b) const {
        const TrackInfo &ta = tr[a], &tb = tr[b];
        switch (s) {
            case LibraryIndex::SortArtist: {
                int c = QString::localeAwareCompare(ta.artist, tb.artist);
                if (c != 0) return c < 0;
                break;
            }
            case LibraryIndex::SortAlbum: {
                int c = QString::localeAwareCompare(ta.album, tb.album);
                if (c != 0) return c < 0;
                if (ta.trackNumber != tb.trackNumber) return ta.trackNumber < tb.trackNumber;
                break;
            }
            case LibraryIndex::SortDuration:
                if (ta.durationMs != tb.durationMs) return ta.durationMs < tb.durationMs;
                break;
            case LibraryIndex::SortAdded:
                if (ta.addedSec != tb.addedSec) return ta.addedSec > tb.addedSec;
                break;
            case LibraryIndex::SortTitle:
            default:
                break;
        }
        int ct = QString::localeAwareCompare(ta.displayTitle(), tb.displayTitle());
        if (ct != 0) return ct < 0;
        return a < b;
    }
};

struct AlbumCmp {
    bool operator()(const AlbumGroup &a, const AlbumGroup &b) const {
        return QString::localeAwareCompare(a.album, b.album) < 0;
    }
};

struct AlbumTrackNoCmp {
    const QVector<TrackInfo> &tr;
    AlbumTrackNoCmp(const QVector<TrackInfo> &t) : tr(t) {}
    bool operator()(int a, int b) const {
        if (tr[a].trackNumber != tr[b].trackNumber)
            return tr[a].trackNumber < tr[b].trackNumber;
        return QString::localeAwareCompare(tr[a].displayTitle(), tr[b].displayTitle()) < 0;
    }
};

struct ArtistCmp {
    bool operator()(const ArtistGroup &a, const ArtistGroup &b) const {
        return QString::localeAwareCompare(a.artist, b.artist) < 0;
    }
};

struct RecentCmp {
    const QVector<TrackInfo> &tr;
    RecentCmp(const QVector<TrackInfo> &t) : tr(t) {}
    bool operator()(int a, int b) const {
        return tr[a].lastPlayedSec > tr[b].lastPlayedSec;
    }
};

struct MostPlayedCmp {
    const QVector<TrackInfo> &tr;
    MostPlayedCmp(const QVector<TrackInfo> &t) : tr(t) {}
    bool operator()(int a, int b) const {
        if (tr[a].playCount != tr[b].playCount) return tr[a].playCount > tr[b].playCount;
        return tr[a].lastPlayedSec > tr[b].lastPlayedSec;
    }
};

LibraryIndex::LibraryIndex(QObject *parent)
    : QObject(parent), statsTimer_(0), statsDirty_(false) {
    invalidateDerivedCaches();
}

LibraryIndex::~LibraryIndex() {
    flushPendingStats();
}

void LibraryIndex::invalidateDerivedCaches() const {
    for (int i = 0; i < 5; ++i) {
        sortValid_[i] = false;
        cachedSorts_[i].clear();
    }
    albumsValid_ = artistsValid_ = genresValid_ = yearsValid_ = foldersValid_ = false;
    cachedAlbums_.clear();
    cachedArtists_.clear();
    cachedGenres_.clear();
    cachedYears_.clear();
    cachedFolders_.clear();
}

QString LibraryIndex::statKey(const QString &path, qint64 cueStartMs) {
    return path + QLatin1Char('|') + QString::number(cueStartMs);
}

void LibraryIndex::rebuildLookup() {
    lookup_.clear();
    searchKeys_.resize(tracks_.size());
    for (int i = 0; i < tracks_.size(); ++i) {
        tracks_[i].id = i;
        lookup_.insert(statKey(tracks_[i].path, tracks_[i].cueStartMs), i);
        SearchKey &sk = searchKeys_[i];
        sk.title = tracks_[i].title.toLower();
        sk.artist = tracks_[i].artist.toLower();
        sk.album = tracks_[i].album.toLower();
        sk.file = tracks_[i].fileName.toLower();
    }
    invalidateDerivedCaches();
}

void LibraryIndex::applyStatsToTracks() {
    for (int i = 0; i < tracks_.size(); ++i) {
        QString k = statKey(tracks_[i].path, tracks_[i].cueStartMs);
        if (stats_.contains(k)) {
            const TrackStat &st = stats_[k];
            tracks_[i].playCount = st.playCount;
            tracks_[i].lastPlayedSec = st.lastPlayedSec;
            tracks_[i].favorite = st.favorite;
        }
    }
}

bool LibraryIndex::loadStats() {
    stats_.clear();
    QFile f(Paths::statsFile());
    if (!f.open(QIODevice::ReadOnly)) return false;
    QDataStream in(&f);
    in.setVersion(QDataStream::Qt_4_6);
    quint32 m = 0, v = 0;
    in >> m >> v;
    if (m != kStatsMagic || v != kStatsVersion) return false;
    qint32 count = 0;
    in >> count;
    if (count < 0 || count > 500000) return false;
    for (int i = 0; i < count; ++i) {
        QString k;
        qint32 pc = 0;
        qint64 lp = 0;
        bool fav = false;
        in >> k >> pc >> lp >> fav;
        if (in.status() != QDataStream::Ok) return false;
        TrackStat st;
        st.playCount = pc;
        st.lastPlayedSec = lp;
        st.favorite = fav;
        stats_.insert(k, st);
    }
    return true;
}

bool LibraryIndex::saveStats() const {
    QString path = Paths::statsFile();
    QString tmp = path + QLatin1String(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly)) return false;
    QDataStream out(&f);
    out.setVersion(QDataStream::Qt_4_6);
    out << kStatsMagic << kStatsVersion << (qint32)stats_.size();
    QHash<QString, TrackStat>::const_iterator it = stats_.constBegin();
    while (it != stats_.constEnd()) {
        out << it.key() << (qint32)it.value().playCount
            << (qint64)it.value().lastPlayedSec << it.value().favorite;
        ++it;
    }
    f.flush();
    f.close();
    if (out.status() != QDataStream::Ok) {
        QFile::remove(tmp);
        return false;
    }
    QFile::remove(path);
    if (!QFile::rename(tmp, path)) {
        QFile::remove(tmp);
        return false;
    }
    statsDirty_ = false;
    return true;
}

void LibraryIndex::scheduleStatsSave() {
    statsDirty_ = true;
    if (!statsTimer_) {
        statsTimer_ = new QTimer(this);
        statsTimer_->setSingleShot(true);
        connect(statsTimer_, SIGNAL(timeout()), this, SLOT(onStatsSaveTimeout()));
    }
    statsTimer_->start(1500);
}

void LibraryIndex::onStatsSaveTimeout() {
    if (statsDirty_) saveStats();
}

void LibraryIndex::flushPendingStats() {
    if (statsTimer_ && statsTimer_->isActive()) statsTimer_->stop();
    if (statsDirty_) saveStats();
}

bool LibraryIndex::load() {
    loadStats();
    tracks_.clear();
    lookup_.clear();

    QFile f(Paths::indexFile());
    if (!f.open(QIODevice::ReadOnly)) return false;
    QByteArray all = f.readAll();
    f.close();
    if (all.size() < 16) return false;

    QDataStream hdrStream(all);
    hdrStream.setVersion(QDataStream::Qt_4_6);
    quint32 magic = 0, ver = 0, payloadLen = 0;
    quint16 crc = 0;
    hdrStream >> magic >> ver >> payloadLen >> crc;
    if (magic != kIdxMagic || ver != kIdxVersion || (int)payloadLen + 14 != all.size()) {
        Log::warn(QLatin1String("LibraryIndex: invalid header, discarding corrupt index"));
        QFile::remove(Paths::indexFile());
        return false;
    }

    QByteArray payload = QByteArray::fromRawData(all.constData() + 14, all.size() - 14);
    quint16 actualCrc = qChecksum(payload.constData(), (uint)payload.size());
    if (actualCrc != crc) {
        Log::warn(QLatin1String("LibraryIndex: checksum mismatch, discarding corrupt index"));
        QFile::remove(Paths::indexFile());
        return false;
    }

    QDataStream in(payload);
    in.setVersion(QDataStream::Qt_4_6);
    qint32 count = 0;
    in >> count;
    if (count < 0 || count > 200000) return false;

    tracks_.reserve(count);
    for (int i = 0; i < count; ++i) {
        TrackInfo t;
        qint32 yr = 0, trk = 0, sr = 0, ch = 0, bps = 0, br = 0;
        in >> t.path >> t.fileName >> t.folderPath
           >> t.title >> t.artist >> t.album >> t.albumArtist >> t.genre
           >> yr >> trk >> t.durationMs >> sr >> ch >> bps >> br >> t.isVbr >> t.codecName
           >> t.fileSize >> t.mtimeSec >> t.addedSec >> t.albumKey
           >> t.hasCover >> t.isCue >> t.cueStartMs >> t.cueEndMs
           >> t.replayGain.hasTrack >> t.replayGain.trackGainDb >> t.replayGain.trackPeak
           >> t.replayGain.hasAlbum >> t.replayGain.albumGainDb >> t.replayGain.albumPeak;
        if (in.status() != QDataStream::Ok) {
            tracks_.clear();
            QFile::remove(Paths::indexFile());
            return false;
        }
        t.year = yr; t.trackNumber = trk;
        t.sampleRate = sr; t.channels = ch; t.bitsPerSample = bps; t.bitrateKbps = br;
        tracks_.append(t);
    }

    rebuildLookup();
    applyStatsToTracks();
    emit libraryChanged();
    return true;
}

bool LibraryIndex::save() const {
    QByteArray payload;
    {
        QBuffer buf(&payload);
        buf.open(QIODevice::WriteOnly);
        QDataStream out(&buf);
        out.setVersion(QDataStream::Qt_4_6);
        out << (qint32)tracks_.size();
        for (int i = 0; i < tracks_.size(); ++i) {
            const TrackInfo &t = tracks_[i];
            out << t.path << t.fileName << t.folderPath
                << t.title << t.artist << t.album << t.albumArtist << t.genre
                << (qint32)t.year << (qint32)t.trackNumber << t.durationMs
                << (qint32)t.sampleRate << (qint32)t.channels << (qint32)t.bitsPerSample
                << (qint32)t.bitrateKbps << t.isVbr << t.codecName
                << t.fileSize << t.mtimeSec << t.addedSec << t.albumKey
                << t.hasCover << t.isCue << t.cueStartMs << t.cueEndMs
                << t.replayGain.hasTrack << t.replayGain.trackGainDb << t.replayGain.trackPeak
                << t.replayGain.hasAlbum << t.replayGain.albumGainDb << t.replayGain.albumPeak;
        }
    }

    quint16 crc = qChecksum(payload.constData(), (uint)payload.size());
    QFile f(Paths::indexFile());
    if (!f.open(QIODevice::WriteOnly)) return false;
    QDataStream hdr(&f);
    hdr.setVersion(QDataStream::Qt_4_6);
    hdr << kIdxMagic << kIdxVersion << (quint32)payload.size() << crc;
    f.write(payload);
    f.flush();
    f.close();
    if (statsTimer_ && statsTimer_->isActive()) statsTimer_->stop();
    saveStats();
    return true;
}

void LibraryIndex::clear() {
    tracks_.clear();
    lookup_.clear();
    searchKeys_.clear();
    invalidateDerivedCaches();
    save();
    emit libraryChanged();
}

void LibraryIndex::replaceTracks(const QVector<TrackInfo> &tracks) {
    tracks_ = tracks;
    rebuildLookup();
    applyStatsToTracks();
    save();
    emit libraryChanged();
}

int LibraryIndex::findTrack(const QString &path, qint64 cueStartMs) const {
    QString k = statKey(QDir::cleanPath(path), cueStartMs);
    return lookup_.value(k, -1);
}

QVector<int> LibraryIndex::allTrackIndices(SortField sort) const {
    int si = qBound(0, (int)sort, 4);
    if (sortValid_[si]) return cachedSorts_[si];
    QVector<int> idx(tracks_.size());
    for (int i = 0; i < tracks_.size(); ++i) idx[i] = i;
    std::sort(idx.begin(), idx.end(), TrackSortCmp(tracks_, (SortField)si));
    cachedSorts_[si] = idx;
    sortValid_[si] = true;
    return cachedSorts_[si];
}

QVector<AlbumGroup> LibraryIndex::albums() const {
    if (albumsValid_) return cachedAlbums_;
    QHash<QString, int> map;
    QVector<AlbumGroup> out;
    for (int i = 0; i < tracks_.size(); ++i) {
        const TrackInfo &t = tracks_[i];
        int gIdx = map.value(t.albumKey, -1);
        if (gIdx < 0) {
            AlbumGroup ag;
            ag.album = t.album;
            ag.artist = t.albumArtist.isEmpty() ? t.artist : t.albumArtist;
            ag.albumKey = t.albumKey;
            ag.year = t.year;
            gIdx = out.size();
            map.insert(t.albumKey, gIdx);
            out.append(ag);
        }
        AlbumGroup &g = out[gIdx];
        g.trackIndices.append(i);
        if (g.year == 0 && t.year > 0) g.year = t.year;
    }

    std::sort(out.begin(), out.end(), AlbumCmp());
    for (int i = 0; i < out.size(); ++i) {
        std::sort(out[i].trackIndices.begin(), out[i].trackIndices.end(), AlbumTrackNoCmp(tracks_));
    }
    cachedAlbums_ = out;
    albumsValid_ = true;
    return cachedAlbums_;
}

QVector<ArtistGroup> LibraryIndex::artists() const {
    if (artistsValid_) return cachedArtists_;
    QHash<QString, int> map;
    QVector<ArtistGroup> out;
    QVector<QSet<QString> > seenAlbums;
    for (int i = 0; i < tracks_.size(); ++i) {
        const TrackInfo &t = tracks_[i];
        const QString &key = t.artist;
        int gIdx = map.value(key, -1);
        if (gIdx < 0) {
            ArtistGroup ag;
            ag.artist = key;
            gIdx = out.size();
            map.insert(key, gIdx);
            out.append(ag);
            seenAlbums.append(QSet<QString>());
        }
        ArtistGroup &g = out[gIdx];
        g.trackIndices.append(i);
        if (!seenAlbums[gIdx].contains(t.albumKey)) {
            seenAlbums[gIdx].insert(t.albumKey);
            g.albumKeys.append(t.albumKey);
        }
    }
    std::sort(out.begin(), out.end(), ArtistCmp());
    cachedArtists_ = out;
    artistsValid_ = true;
    return cachedArtists_;
}

QVector<CategoryGroup> LibraryIndex::genres() const {
    if (genresValid_) return cachedGenres_;
    QHash<QString, int> map;
    QVector<CategoryGroup> out;
    QString uncat = QString::fromUtf8("未分类");
    for (int i = 0; i < tracks_.size(); ++i) {
        const QString &g = tracks_[i].genre.isEmpty() ? uncat : tracks_[i].genre;
        int gIdx = map.value(g, -1);
        if (gIdx < 0) {
            CategoryGroup cg; cg.name = g; cg.key = g;
            gIdx = out.size();
            map.insert(g, gIdx);
            out.append(cg);
        }
        out[gIdx].trackIndices.append(i);
    }
    cachedGenres_ = out;
    genresValid_ = true;
    return cachedGenres_;
}

QVector<CategoryGroup> LibraryIndex::years() const {
    if (yearsValid_) return cachedYears_;
    QMap<int, QVector<int> > map;
    for (int i = 0; i < tracks_.size(); ++i) {
        map[tracks_[i].year].append(i);
    }
    QVector<CategoryGroup> out;
    QList<int> keys = map.keys();
    for (int i = keys.size() - 1; i >= 0; --i) {
        int y = keys[i];
        CategoryGroup cg;
        cg.name = (y > 0) ? QString::number(y) : QString::fromUtf8("未知年代");
        cg.key = QString::number(y);
        cg.trackIndices = map[y];
        out.append(cg);
    }
    cachedYears_ = out;
    yearsValid_ = true;
    return cachedYears_;
}

QVector<CategoryGroup> LibraryIndex::folders() const {
    if (foldersValid_) return cachedFolders_;
    QHash<QString, int> map;
    QVector<CategoryGroup> out;
    for (int i = 0; i < tracks_.size(); ++i) {
        const QString &fp = tracks_[i].folderPath;
        int gIdx = map.value(fp, -1);
        if (gIdx < 0) {
            CategoryGroup cg;
            cg.key = fp;
            cg.name = QFileInfo(fp).fileName();
            if (cg.name.isEmpty()) cg.name = fp;
            gIdx = out.size();
            map.insert(fp, gIdx);
            out.append(cg);
        }
        out[gIdx].trackIndices.append(i);
    }
    cachedFolders_ = out;
    foldersValid_ = true;
    return cachedFolders_;
}

QVector<int> LibraryIndex::favorites() const {
    QVector<int> out;
    for (int i = 0; i < tracks_.size(); ++i) {
        if (tracks_[i].favorite) out.append(i);
    }
    return out;
}

QVector<int> LibraryIndex::recentPlayed(int limit) const {
    QVector<int> out;
    for (int i = 0; i < tracks_.size(); ++i) {
        if (tracks_[i].lastPlayedSec > 0) out.append(i);
    }
    std::sort(out.begin(), out.end(), RecentCmp(tracks_));
    if (out.size() > limit) out.resize(limit);
    return out;
}

QVector<int> LibraryIndex::mostPlayed(int limit) const {
    QVector<int> out;
    for (int i = 0; i < tracks_.size(); ++i) {
        if (tracks_[i].playCount > 0) out.append(i);
    }
    std::sort(out.begin(), out.end(), MostPlayedCmp(tracks_));
    if (out.size() > limit) out.resize(limit);
    return out;
}

SearchResults LibraryIndex::search(const QString &query) const {
    SearchResults res;
    QString q = query.trimmed().toLower();
    if (q.isEmpty()) return res;
    int n = qMin(tracks_.size(), searchKeys_.size());
    // QString::contains runs a plain O(n*m) scan on Qt 4.7. Most fields do not
    // even contain the first query character, so a memchr-style single-character
    // probe rejects them before the full substring search is attempted. This
    // keeps per-keystroke search responsive on a 434 MHz ARM11 with 1000+ tracks.
    const QChar qc0 = q.at(0);
    for (int i = 0; i < n; ++i) {
        const SearchKey &sk = searchKeys_[i];
        if (sk.title.indexOf(qc0) >= 0 && sk.title.contains(q)) {
            res.byTitle.append(i);
        } else if (sk.artist.indexOf(qc0) >= 0 && sk.artist.contains(q)) {
            res.byArtist.append(i);
        } else if (sk.album.indexOf(qc0) >= 0 && sk.album.contains(q)) {
            res.byAlbum.append(i);
        } else if (sk.file.indexOf(qc0) >= 0 && sk.file.contains(q)) {
            res.byFileName.append(i);
        }
    }
    return res;
}

void LibraryIndex::setFavorite(int trackIndex, bool fav) {
    if (trackIndex < 0 || trackIndex >= tracks_.size()) return;
    tracks_[trackIndex].favorite = fav;
    QString k = statKey(tracks_[trackIndex].path, tracks_[trackIndex].cueStartMs);
    stats_[k].favorite = fav;
    scheduleStatsSave();
    emit statsChanged();
}

void LibraryIndex::toggleFavorite(int trackIndex) {
    if (trackIndex < 0 || trackIndex >= tracks_.size()) return;
    setFavorite(trackIndex, !tracks_[trackIndex].favorite);
}

void LibraryIndex::recordStarted(const QString &path, qint64 cueStartMs) {
    QString clean = QDir::cleanPath(path);
    qint64 now = QDateTime::currentDateTime().toTime_t();
    QString k = statKey(clean, cueStartMs);
    stats_[k].lastPlayedSec = now;
    int idx = findTrack(clean, cueStartMs);
    if (idx >= 0) tracks_[idx].lastPlayedSec = now;
    scheduleStatsSave();
    emit statsChanged();
}

void LibraryIndex::recordCompleted(const QString &path, qint64 cueStartMs) {
    QString clean = QDir::cleanPath(path);
    QString k = statKey(clean, cueStartMs);
    stats_[k].playCount += 1;
    int idx = findTrack(clean, cueStartMs);
    if (idx >= 0) tracks_[idx].playCount = stats_[k].playCount;
    scheduleStatsSave();
    emit statsChanged();
}

QString LibraryIndex::playlistFile(const QString &name) const {
    QString safe = name;
    safe.replace(QLatin1Char('/'), QLatin1Char('_')).replace(QLatin1Char('\\'), QLatin1Char('_'));
    return Paths::playlistsDir() + QLatin1Char('/') + safe + QLatin1String(".m3u8");
}

QStringList LibraryIndex::playlistNames() const {
    QDir d(Paths::playlistsDir());
    QStringList files = d.entryList(QStringList() << QLatin1String("*.m3u8") << QLatin1String("*.m3u"),
                                    QDir::Files, QDir::Name);
    QStringList names;
    for (int i = 0; i < files.size(); ++i) {
        names << QFileInfo(files[i]).completeBaseName();
    }
    return names;
}

bool LibraryIndex::createPlaylist(const QString &name) {
    if (name.trimmed().isEmpty()) return false;
    QDir().mkpath(Paths::playlistsDir());
    QString p = playlistFile(name.trimmed());
    if (QFileInfo(p).exists()) return false;
    bool ok = M3uCodec::exportFile(p, QStringList());
    if (ok) emit playlistsChanged();
    return ok;
}

bool LibraryIndex::renamePlaylist(const QString &oldName, const QString &newName) {
    if (newName.trimmed().isEmpty()) return false;
    QString src = playlistFile(oldName);
    QString dst = playlistFile(newName.trimmed());
    if (!QFileInfo(src).exists() || QFileInfo(dst).exists()) return false;
    bool ok = QFile::rename(src, dst);
    if (ok) emit playlistsChanged();
    return ok;
}

bool LibraryIndex::deletePlaylist(const QString &name) {
    bool ok = QFile::remove(playlistFile(name));
    if (ok) emit playlistsChanged();
    return ok;
}

QVector<int> LibraryIndex::playlistTracks(const QString &name) const {
    QVector<int> out;
    QStringList paths = M3uCodec::importFile(playlistFile(name));
    for (int i = 0; i < paths.size(); ++i) {
        int idx = findTrack(paths[i], 0);
        if (idx >= 0) out.append(idx);
    }
    return out;
}

bool LibraryIndex::setPlaylistTracks(const QString &name, const QVector<int> &indices) {
    QStringList paths, titles;
    for (int i = 0; i < indices.size(); ++i) {
        int idx = indices[i];
        if (idx >= 0 && idx < tracks_.size()) {
            paths << tracks_[idx].path;
            titles << tracks_[idx].displayTitle();
        }
    }
    bool ok = M3uCodec::exportFile(playlistFile(name), paths, titles);
    if (ok) emit playlistsChanged();
    return ok;
}

bool LibraryIndex::addToPlaylist(const QString &name, int trackIndex) {
    if (trackIndex < 0 || trackIndex >= tracks_.size()) return false;
    QVector<int> cur = playlistTracks(name);
    cur.append(trackIndex);
    return setPlaylistTracks(name, cur);
}

bool LibraryIndex::importM3uPlaylist(const QString &m3uPath) {
    QStringList paths = M3uCodec::importFile(m3uPath);
    if (paths.isEmpty()) return false;
    QString name = QFileInfo(m3uPath).completeBaseName();
    QStringList valid, titles;
    for (int i = 0; i < paths.size(); ++i) {
        int idx = findTrack(paths[i], 0);
        valid << paths[i];
        titles << (idx >= 0 ? tracks_[idx].displayTitle() : QFileInfo(paths[i]).completeBaseName());
    }
    QDir().mkpath(Paths::playlistsDir());
    bool ok = M3uCodec::exportFile(playlistFile(name), valid, titles);
    if (ok) emit playlistsChanged();
    return ok;
}

bool LibraryIndex::exportM3uPlaylist(const QString &name, const QString &destPath) const {
    QVector<int> indices = playlistTracks(name);
    QStringList paths, titles;
    for (int i = 0; i < indices.size(); ++i) {
        paths << tracks_[indices[i]].path;
        titles << tracks_[indices[i]].displayTitle();
    }
    return M3uCodec::exportFile(destPath, paths, titles);
}

bool LibraryIndex::deleteTrackFile(int trackIndex) {
    if (trackIndex < 0 || trackIndex >= tracks_.size()) return false;
    QString p = tracks_[trackIndex].path;
    if (!tracks_[trackIndex].isCue) {
        if (!QFile::remove(p)) return false;
    }
    tracks_.remove(trackIndex);
    rebuildLookup();
    save();
    emit libraryChanged();
    return true;
}

} // namespace cr
