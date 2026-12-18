#include "library/CoverCache.h"
#include "core/Paths.h"
#include "ui/Placeholder.h"
#include <QBuffer>
#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>

namespace cr {

CoverCache &CoverCache::instance() {
    static CoverCache cc;
    return cc;
}

CoverCache::CoverCache() : memCache_(8 * 1024 * 1024) {}

QString CoverCache::hashKey(const QString &albumKey) const {
    QHash<QString, QString>::const_iterator it = hashMemo_.constFind(albumKey);
    if (it != hashMemo_.constEnd()) return it.value();
    QByteArray h = QCryptographicHash::hash(albumKey.toUtf8(), QCryptographicHash::Md5);
    QString res = QString::fromLatin1(h.toHex());
    if (hashMemo_.size() > 4096) hashMemo_.clear();
    hashMemo_.insert(albumKey, res);
    return res;
}

QString CoverCache::diskPath(const QString &albumKey, SizeTier tier) const {
    QString hk = hashKey(albumKey);
    return Paths::coversDir() + QString::fromLatin1("/%1_%2.jpg").arg(hk).arg((int)tier);
}

bool CoverCache::hasDiskCache(const QString &albumKey) const {
    QString missKey = albumKey + QLatin1String("_300");
    if (missingTiers_.contains(missKey)) return false;
    bool exists = QFileInfo(diskPath(albumKey, TierLarge)).exists();
    if (!exists) missingTiers_.insert(missKey);
    return exists;
}

bool CoverCache::writeScaledTiers(const QString &albumKey, const QByteArray &bytes, const QString &filePath) {
    if (hasDiskCache(albumKey)) return true;

    QBuffer buf;
    QImageReader reader;
    if (!bytes.isEmpty()) {
        buf.setData(bytes);
        buf.open(QIODevice::ReadOnly);
        reader.setDevice(&buf);
    } else if (!filePath.isEmpty()) {
        reader.setFileName(filePath);
    } else {
        return false;
    }

    if (!reader.canRead()) return false;
    QSize orig = reader.size();
    if (orig.isValid() && (orig.width() > 300 || orig.height() > 300)) {
        if (orig.width() > 4096 || orig.height() > 4096) return false;
        QSize target = orig;
        target.scale(300, 300, Qt::KeepAspectRatio);
        reader.setScaledSize(target);
    }
    QImage large = reader.read();
    if (large.isNull()) return false;

#ifdef __SYMBIAN32__
    const Qt::TransformationMode kScaleMode = Qt::FastTransformation;
#else
    const Qt::TransformationMode kScaleMode = Qt::SmoothTransformation;
#endif

    if (large.width() != 300 || large.height() != 300) {
        large = large.scaled(300, 300, Qt::KeepAspectRatioByExpanding, kScaleMode);
        if (large.width() > 300 || large.height() > 300) {
            int x = (large.width() - 300) / 2;
            int y = (large.height() - 300) / 2;
            large = large.copy(x, y, 300, 300);
        }
    }

    QDir().mkpath(Paths::coversDir());
    large.save(diskPath(albumKey, TierLarge), "JPG", 85);
    large.scaled(120, 120, Qt::IgnoreAspectRatio, kScaleMode)
         .save(diskPath(albumKey, TierGrid), "JPG", 82);
    large.scaled(64, 64, Qt::IgnoreAspectRatio, kScaleMode)
         .save(diskPath(albumKey, TierSmall), "JPG", 80);

    missingTiers_.remove(albumKey + QLatin1String("_300"));
    missingTiers_.remove(albumKey + QLatin1String("_120"));
    missingTiers_.remove(albumKey + QLatin1String("_64"));
    return true;
}

bool CoverCache::ensureCachedFromBytes(const QString &albumKey, const QByteArray &imageData) {
    if (imageData.isEmpty()) return false;
    return writeScaledTiers(albumKey, imageData, QString());
}

bool CoverCache::ensureCachedFromFile(const QString &albumKey, const QString &imagePath) {
    if (imagePath.isEmpty()) return false;
    return writeScaledTiers(albumKey, QByteArray(), imagePath);
}

QPixmap CoverCache::getPixmap(const QString &albumKey, int sizePx, bool allowDiskLoad) {
    SizeTier tier = TierLarge;
    if (sizePx <= 72) tier = TierSmall;
    else if (sizePx <= 150) tier = TierGrid;

    // Key RAM cache directly by albumKey + sizePx -> zero MD5 on cache hit.
    QString mkey = albumKey;
    mkey.append(QChar(0x1f));
    mkey.append(QString::number(sizePx));
    if (QPixmap *cached = memCache_.object(mkey)) {
        return *cached;
    }

    QString missKey = albumKey;
    missKey.append(QChar('_'));
    missKey.append(QString::number((int)tier));
    if (missingTiers_.contains(missKey)) {
        QPixmap ph = Placeholder::albumArt(albumKey, sizePx);
        memCache_.insert(mkey, new QPixmap(ph), qMax(1024, sizePx * sizePx * 2));
        return ph;
    }

    if (!allowDiskLoad) {
        return Placeholder::albumArt(albumKey, sizePx);
    }

    QString dp = diskPath(albumKey, tier);
    if (QFileInfo(dp).exists()) {
        QImage img(dp);
        if (!img.isNull()) {
            if (img.width() != sizePx || img.height() != sizePx) {
#ifdef __SYMBIAN32__
                const Qt::TransformationMode sm = Qt::FastTransformation;
#else
                const Qt::TransformationMode sm = Qt::SmoothTransformation;
#endif
                img = img.scaled(sizePx, sizePx, Qt::KeepAspectRatioByExpanding, sm);
            }
#ifdef __SYMBIAN32__
            img = img.convertToFormat(QImage::Format_RGB16);
#endif
            QPixmap pm = QPixmap::fromImage(img);
            int bpp = (img.depth() <= 16) ? 2 : 4;
            int cost = qMax(1024, pm.width() * pm.height() * bpp);
            memCache_.insert(mkey, new QPixmap(pm), cost);
            return pm;
        }
    }

    missingTiers_.insert(missKey);
    QPixmap ph = Placeholder::albumArt(albumKey, sizePx);
    memCache_.insert(mkey, new QPixmap(ph), qMax(1024, sizePx * sizePx * 2));
    return ph;
}

QRgb CoverCache::dominantColor(const QString &albumKey) {
    QHash<QString, QRgb>::const_iterator it = colorCache_.constFind(albumKey);
    if (it != colorCache_.constEnd()) return it.value();

    QRgb result = 0;
    if (!missingTiers_.contains(albumKey + QLatin1String("_64"))) {
        QString dp = diskPath(albumKey, TierSmall);
        if (QFileInfo(dp).exists()) {
            QImage img(dp);
            if (!img.isNull()) {
                img = img.scaled(32, 32, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                         .convertToFormat(QImage::Format_RGB32);
                qint64 rSum = 0, gSum = 0, bSum = 0, wSum = 0;
                for (int y = 0; y < img.height(); ++y) {
                    const QRgb *line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
                    for (int x = 0; x < img.width(); ++x) {
                        QRgb px = line[x];
                        int pr = qRed(px);
                        int pg = qGreen(px);
                        int pb = qBlue(px);
                        int mx = qMax(pr, qMax(pg, pb));
                        int mn = qMin(pr, qMin(pg, pb));
                        int w = 4 + (mx - mn); // integer saturation weighting
                        rSum += (qint64)pr * w;
                        gSum += (qint64)pg * w;
                        bSum += (qint64)pb * w;
                        wSum += w;
                    }
                }
                if (wSum > 0) {
                    result = qRgb(qBound(0, (int)(rSum / wSum), 255),
                                  qBound(0, (int)(gSum / wSum), 255),
                                  qBound(0, (int)(bSum / wSum), 255));
                }
            }
        }
    }
    colorCache_.insert(albumKey, result);
    return result;
}

void CoverCache::clearAll() {
    memCache_.clear();
    colorCache_.clear();
    hashMemo_.clear();
    missingTiers_.clear();
    QDir d(Paths::coversDir());
    QStringList files = d.entryList(QDir::Files);
    for (int i = 0; i < files.size(); ++i) {
        d.remove(files[i]);
    }
}

} // namespace cr
