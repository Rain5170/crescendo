#include "library/Cue.h"
#include "library/TextDecode.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace cr {

struct CueRawEntry {
    int trackNo;
    QString title;
    QString performer;
    QString file;
    qint64 index01Ms;
};

static qint64 parseCueTimeMs(const QString &t) {
    QStringList parts = t.trimmed().split(QLatin1Char(':'));
    if (parts.size() != 3) return -1;
    qint64 mm = parts[0].toLongLong();
    qint64 ss = parts[1].toLongLong();
    qint64 ff = parts[2].toLongLong(); // 75 frames per second
    return (mm * 60LL + ss) * 1000LL + (ff * 1000LL / 75LL);
}

static QString unquote(const QString &s) {
    QString t = s.trimmed();
    if (t.size() >= 2 && t.startsWith(QLatin1Char('"')) && t.endsWith(QLatin1Char('"'))) {
        return t.mid(1, t.size() - 2);
    }
    return t;
}

QVector<TrackInfo> CueParser::parseFile(const QString &cuePath, qint64 audioDurationMs) {
    QVector<TrackInfo> out;
    QFile f(cuePath);
    if (!f.open(QIODevice::ReadOnly)) return out;
    QString text = TextDecode::decodeAuto(f.readAll());
    f.close();

    QDir baseDir = QFileInfo(cuePath).dir();
    QString albumTitle, albumPerformer, currentFile;
    int currentGenreYear = 0;
    QString currentGenre;

    QVector<CueRawEntry> entries;
    int curIdx = -1;

    QStringList lines = text.split(QRegExp(QLatin1String("[\r\n]+")), QString::SkipEmptyParts);
    for (int i = 0; i < lines.size(); ++i) {
        QString line = lines[i].trimmed();
        if (line.isEmpty()) continue;

        if (line.startsWith(QLatin1String("REM "), Qt::CaseInsensitive)) {
            QString rest = line.mid(4).trimmed();
            if (rest.startsWith(QLatin1String("DATE "), Qt::CaseInsensitive)) {
                currentGenreYear = rest.mid(5).trimmed().left(4).toInt();
            } else if (rest.startsWith(QLatin1String("GENRE "), Qt::CaseInsensitive)) {
                currentGenre = unquote(rest.mid(6));
            }
            continue;
        }
        if (line.startsWith(QLatin1String("FILE "), Qt::CaseInsensitive)) {
            int q1 = line.indexOf(QLatin1Char('"'));
            int q2 = line.lastIndexOf(QLatin1Char('"'));
            if (q1 >= 0 && q2 > q1) {
                currentFile = baseDir.absoluteFilePath(line.mid(q1 + 1, q2 - q1 - 1));
            }
            continue;
        }
        if (line.startsWith(QLatin1String("TRACK "), Qt::CaseInsensitive)) {
            QStringList toks = line.split(QRegExp(QLatin1String("\\s+")), QString::SkipEmptyParts);
            CueRawEntry e;
            e.trackNo = toks.size() >= 2 ? toks[1].toInt() : (entries.size() + 1);
            e.file = currentFile;
            e.index01Ms = -1;
            entries.append(e);
            curIdx = entries.size() - 1;
            continue;
        }
        if (line.startsWith(QLatin1String("TITLE "), Qt::CaseInsensitive)) {
            QString val = unquote(line.mid(6));
            if (curIdx >= 0) entries[curIdx].title = val;
            else albumTitle = val;
            continue;
        }
        if (line.startsWith(QLatin1String("PERFORMER "), Qt::CaseInsensitive)) {
            QString val = unquote(line.mid(10));
            if (curIdx >= 0) entries[curIdx].performer = val;
            else albumPerformer = val;
            continue;
        }
        if (curIdx >= 0 && line.startsWith(QLatin1String("INDEX 01 "), Qt::CaseInsensitive)) {
            entries[curIdx].index01Ms = parseCueTimeMs(line.mid(9));
        }
    }

    for (int i = 0; i < entries.size(); ++i) {
        const CueRawEntry &e = entries[i];
        if (e.file.isEmpty() || !QFileInfo(e.file).exists() || e.index01Ms < 0) continue;

        TrackInfo ti;
        ti.path = e.file;
        ti.fileName = QFileInfo(e.file).fileName();
        ti.folderPath = QFileInfo(e.file).absolutePath();
        ti.title = e.title.isEmpty() ? QString::fromLatin1("Track %1").arg(e.trackNo) : e.title;
        ti.artist = e.performer.isEmpty() ? albumPerformer : e.performer;
        ti.album = albumTitle.isEmpty() ? QFileInfo(cuePath).completeBaseName() : albumTitle;
        ti.albumArtist = albumPerformer;
        ti.genre = currentGenre;
        ti.year = currentGenreYear;
        ti.trackNumber = e.trackNo;
        ti.isCue = true;
        ti.cueStartMs = e.index01Ms;

        qint64 endMs = -1;
        for (int j = i + 1; j < entries.size(); ++j) {
            if (entries[j].file == e.file && entries[j].index01Ms > e.index01Ms) {
                endMs = entries[j].index01Ms;
                break;
            }
        }
        if (endMs < 0 && audioDurationMs > e.index01Ms) {
            endMs = audioDurationMs;
        }
        ti.cueEndMs = endMs;
        if (ti.cueEndMs > ti.cueStartMs) {
            ti.durationMs = ti.cueEndMs - ti.cueStartMs;
        }
        ti.albumKey = (ti.album.isEmpty() ? QLatin1String("Unknown") : ti.album) +
                      QLatin1String("|") + ti.albumArtist;
        out.append(ti);
    }
    return out;
}

} // namespace cr
