#include "library/Lrc.h"
#include "library/TextDecode.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegExp>
#include <QStringList>
#include <algorithm>

namespace cr {

static bool lrcLess(const LrcLine &a, const LrcLine &b) {
    return a.timeMs < b.timeMs;
}

QString LrcParser::findSidecarLrc(const QString &audioPath) {
    QFileInfo fi(audioPath);
    QString cand = fi.dir().absoluteFilePath(fi.completeBaseName() + QLatin1String(".lrc"));
    if (QFileInfo(cand).exists()) return cand;
    QString candUp = fi.dir().absoluteFilePath(fi.completeBaseName() + QLatin1String(".LRC"));
    if (QFileInfo(candUp).exists()) return candUp;
    return QString();
}

QVector<LrcLine> LrcParser::parseFile(const QString &lrcPath) {
    QVector<LrcLine> out;
    QFile f(lrcPath);
    if (!f.open(QIODevice::ReadOnly)) return out;
    QString text = TextDecode::decodeAuto(f.readAll());
    f.close();

    QRegExp rx(QLatin1String("\\[(\\d+):(\\d{2})(?:[.:](\\d{1,3}))?\\]"));
    QStringList lines = text.split(QRegExp(QLatin1String("[\r\n]+")), QString::SkipEmptyParts);
    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines[i];
        QVector<qint64> times;
        int pos = 0;
        int lastEnd = 0;
        while ((pos = rx.indexIn(line, pos)) != -1) {
            qint64 mm = rx.cap(1).toLongLong();
            qint64 ss = rx.cap(2).toLongLong();
            QString frac = rx.cap(3);
            qint64 ms = 0;
            if (frac.length() == 1) ms = frac.toLongLong() * 100LL;
            else if (frac.length() == 2) ms = frac.toLongLong() * 10LL;
            else if (frac.length() >= 3) ms = frac.left(3).toLongLong();
            times.append((mm * 60LL + ss) * 1000LL + ms);
            pos += rx.matchedLength();
            lastEnd = pos;
        }
        if (times.isEmpty()) continue;
        QString lyric = line.mid(lastEnd).trimmed();
        for (int k = 0; k < times.size(); ++k) {
            out.append(LrcLine(times[k], lyric));
        }
    }
    std::sort(out.begin(), out.end(), lrcLess);
    return out;
}

int LrcParser::activeLineIndex(const QVector<LrcLine> &lines, qint64 posMs) {
    if (lines.isEmpty()) return -1;
    int idx = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].timeMs <= posMs) idx = i;
        else break;
    }
    return idx;
}

} // namespace cr
