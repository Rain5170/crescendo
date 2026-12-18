#include "ui/Placeholder.h"
#include "ui/Icons.h"
#include <QPainter>
#include <QPixmapCache>

namespace cr {

static quint32 fnv1a(const QString &s) {
    QByteArray b = s.toUtf8();
    quint32 h = 2166136261U;
    for (int i = 0; i < b.size(); ++i) {
        h ^= (unsigned char)b[i];
        h *= 16777619U;
    }
    return h;
}

QPixmap Placeholder::albumArt(const QString &albumKey, int sizePx) {
    if (sizePx < 16) sizePx = 16;
    quint32 h = fnv1a(albumKey.isEmpty() ? QLatin1String("Crescendo") : albumKey);
    QString key = QString::fromLatin1("ph_%1_%2").arg(h, 0, 16).arg(sizePx);
    QPixmap pm;
    if (QPixmapCache::find(key, &pm)) return pm;

    int hue = (int)(h % 360U);
    QColor c1 = QColor::fromHsv(hue, 145, 92);
    QColor c2 = QColor::fromHsv((hue + 38) % 360, 165, 52);
    QColor ring = QColor::fromHsv((hue + 18) % 360, 110, 220, 110);

    pm = QPixmap(sizePx, sizePx);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient g(0, 0, sizePx, sizePx);
    g.setColorAt(0.0, c1);
    g.setColorAt(1.0, c2);
    p.fillRect(0, 0, sizePx, sizePx, g);

    // Stylized vinyl grooves + note center
    p.setPen(QPen(ring, qMax(1, sizePx / 48)));
    p.setBrush(Qt::NoBrush);
    int cx = sizePx / 2, cy = sizePx / 2;
    p.drawEllipse(QPoint(cx, cy), (sizePx * 38) / 100, (sizePx * 38) / 100);
    p.drawEllipse(QPoint(cx, cy), (sizePx * 28) / 100, (sizePx * 28) / 100);

    int rIcon = (sizePx * 36) / 100;
    QRect ir(cx - rIcon / 2, cy - rIcon / 2, rIcon, rIcon);
    Icons::draw(&p, Icons::MusicNote, ir, QColor(255, 255, 255, 210));
    p.end();

    QPixmapCache::insert(key, pm);
    return pm;
}

} // namespace cr
