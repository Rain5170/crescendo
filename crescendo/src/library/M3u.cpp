#include "library/M3u.h"
#include "library/TextDecode.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

namespace cr {

QStringList M3uCodec::importFile(const QString &m3uPath) {
    QStringList paths;
    QFile f(m3uPath);
    if (!f.open(QIODevice::ReadOnly)) return paths;
    QString text = TextDecode::decodeAuto(f.readAll());
    f.close();

    QDir baseDir = QFileInfo(m3uPath).dir();
    QStringList lines = text.split(QRegExp(QLatin1String("[\r\n]+")), QString::SkipEmptyParts);
    for (int i = 0; i < lines.size(); ++i) {
        QString line = lines[i].trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        line.replace(QLatin1Char('\\'), QLatin1Char('/'));
        QFileInfo fi(line);
        if (fi.isRelative()) {
            paths << QDir::cleanPath(baseDir.absoluteFilePath(line));
        } else {
            paths << QDir::cleanPath(line);
        }
    }
    return paths;
}

bool M3uCodec::exportFile(const QString &m3uPath, const QStringList &trackPaths, const QStringList &titles) {
    QFile f(m3uPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    ts.setCodec("UTF-8");
    ts << "#EXTM3U\n";
    QDir baseDir = QFileInfo(m3uPath).dir();
    for (int i = 0; i < trackPaths.size(); ++i) {
        QString title = (i < titles.size() && !titles[i].isEmpty())
            ? titles[i]
            : QFileInfo(trackPaths[i]).completeBaseName();
        ts << "#EXTINF:-1," << title << "\n";
        QString rel = baseDir.relativeFilePath(trackPaths[i]);
        ts << (rel.startsWith(QLatin1String("../..")) ? trackPaths[i] : rel) << "\n";
    }
    f.flush();
    f.close();
    return true;
}

} // namespace cr
