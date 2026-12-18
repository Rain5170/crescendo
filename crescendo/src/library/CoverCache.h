#ifndef CRESCENDO_LIBRARY_COVERCACHE_H
#define CRESCENDO_LIBRARY_COVERCACHE_H

#include <QByteArray>
#include <QCache>
#include <QHash>
#include <QPixmap>
#include <QSet>
#include <QString>

namespace cr {

class CoverCache {
public:
    enum SizeTier {
        TierSmall = 64,   // List rows
        TierGrid  = 120,  // Album grid
        TierLarge = 300   // NowPlaying / CoverFlow
    };

    static CoverCache &instance();

    bool ensureCachedFromBytes(const QString &albumKey, const QByteArray &imageData);
    bool ensureCachedFromFile(const QString &albumKey, const QString &imagePath);
    bool hasDiskCache(const QString &albumKey) const;

    // Main-thread only: returns cached QPixmap or stylized placeholder.
    // Set allowDiskLoad=false during fast kinetic flicks to avoid synchronous microSD JPEG decodes.
    QPixmap getPixmap(const QString &albumKey, int sizePx, bool allowDiskLoad = true);

    // Saturation-weighted average colour of a cover, used for the standby halo. Returns 0 when unknown.
    QRgb dominantColor(const QString &albumKey);

    void clearAll();

private:
    CoverCache();
    QString hashKey(const QString &albumKey) const;
    QString diskPath(const QString &albumKey, SizeTier tier) const;
    bool writeScaledTiers(const QString &albumKey, const QByteArray &bytes, const QString &filePath);

    QCache<QString, QPixmap> memCache_; // max cost = 8 MB
    QHash<QString, QRgb> colorCache_;
    mutable QHash<QString, QString> hashMemo_;
    mutable QSet<QString> missingTiers_;
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_COVERCACHE_H
