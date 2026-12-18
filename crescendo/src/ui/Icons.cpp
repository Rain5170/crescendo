#include "ui/Icons.h"
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>

namespace cr {

static void paintVector(QPainter &p, Icons::Id id, const QColor &c) {
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(c, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (id) {
        case Icons::Play: {
            QPainterPath path;
            path.moveTo(7, 5);
            path.lineTo(19, 12);
            path.lineTo(7, 19);
            path.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawPath(path);
            break;
        }
        case Icons::Pause:
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawRect(6, 5, 4, 14);
            p.drawRect(14, 5, 4, 14);
            break;
        case Icons::Next: {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            QPainterPath path;
            path.moveTo(5, 6); path.lineTo(14, 12); path.lineTo(5, 18); path.closeSubpath();
            p.drawPath(path);
            p.drawRect(16, 6, 3, 12);
            break;
        }
        case Icons::Prev: {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawRect(5, 6, 3, 12);
            QPainterPath path;
            path.moveTo(19, 6); path.lineTo(10, 12); path.lineTo(19, 18); path.closeSubpath();
            p.drawPath(path);
            break;
        }
        case Icons::FastForward: {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            QPainterPath p1, p2;
            p1.moveTo(4, 7); p1.lineTo(12, 12); p1.lineTo(4, 17); p1.closeSubpath();
            p2.moveTo(12, 7); p2.lineTo(20, 12); p2.lineTo(12, 17); p2.closeSubpath();
            p.drawPath(p1); p.drawPath(p2);
            break;
        }
        case Icons::Rewind: {
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            QPainterPath p1, p2;
            p1.moveTo(20, 7); p1.lineTo(12, 12); p1.lineTo(20, 17); p1.closeSubpath();
            p2.moveTo(12, 7); p2.lineTo(4, 12); p2.lineTo(12, 17); p2.closeSubpath();
            p.drawPath(p1); p.drawPath(p2);
            break;
        }
        case Icons::Sequential:
            p.drawLine(4, 12, 19, 12);
            p.drawLine(15, 8, 19, 12);
            p.drawLine(15, 16, 19, 12);
            break;
        case Icons::RepeatAll:
        case Icons::RepeatOne: {
            p.drawRoundedRect(4, 7, 16, 10, 3, 3);
            p.drawLine(15, 4, 18, 7);
            p.drawLine(15, 10, 18, 7);
            if (id == Icons::RepeatOne) {
                p.drawLine(12, 10, 12, 14);
            }
            break;
        }
        case Icons::Shuffle:
            p.drawLine(4, 8, 9, 8);
            p.drawLine(9, 8, 15, 16);
            p.drawLine(15, 16, 20, 16);
            p.drawLine(4, 16, 9, 16);
            p.drawLine(9, 16, 15, 8);
            p.drawLine(15, 8, 20, 8);
            p.drawLine(17, 6, 20, 8);
            p.drawLine(17, 18, 20, 16);
            break;
        case Icons::Eq:
            p.drawLine(6, 5, 6, 19);
            p.drawLine(12, 5, 12, 19);
            p.drawLine(18, 5, 18, 19);
            p.setBrush(c);
            p.drawEllipse(QPointF(6, 14), 2.2, 2.2);
            p.drawEllipse(QPointF(12, 9), 2.2, 2.2);
            p.drawEllipse(QPointF(18, 13), 2.2, 2.2);
            break;
        case Icons::Favorite:
        case Icons::FavoriteFilled: {
            QPainterPath h;
            h.moveTo(12, 19);
            h.cubicTo(5, 14, 4, 9, 7, 6.5);
            h.cubicTo(9.5, 4.5, 12, 7, 12, 8.5);
            h.cubicTo(12, 7, 14.5, 4.5, 17, 6.5);
            h.cubicTo(20, 9, 19, 14, 12, 19);
            if (id == Icons::FavoriteFilled) p.setBrush(c);
            p.drawPath(h);
            break;
        }
        case Icons::Search:
            p.drawEllipse(QPointF(10.5, 10.5), 5.5, 5.5);
            p.drawLine(14.5, 14.5, 19.5, 19.5);
            break;
        case Icons::Settings:
            p.drawEllipse(QPointF(12, 12), 4.0, 4.0);
            for (int i = 0; i < 8; ++i) {
                if (i == 0) p.drawLine(12, 4, 12, 6);
                else if (i == 1) p.drawLine(12, 18, 12, 20);
                else if (i == 2) p.drawLine(4, 12, 6, 12);
                else if (i == 3) p.drawLine(18, 12, 20, 12);
                else if (i == 4) p.drawLine(6, 6, 8, 8);
                else if (i == 5) p.drawLine(16, 16, 18, 18);
                else if (i == 6) p.drawLine(18, 6, 16, 8);
                else if (i == 7) p.drawLine(8, 16, 6, 18);
            }
            break;
        case Icons::Back:
            p.drawLine(19, 12, 6, 12);
            p.drawLine(11, 7, 6, 12);
            p.drawLine(11, 17, 6, 12);
            break;
        case Icons::Home: {
            QPainterPath hp;
            hp.moveTo(4, 11); hp.lineTo(12, 4); hp.lineTo(20, 11);
            p.drawPath(hp);
            p.drawRect(7, 11, 10, 8);
            break;
        }
        case Icons::Library:
            p.drawRect(5, 5, 4, 14);
            p.drawRect(10, 7, 4, 12);
            p.drawLine(16, 6, 19, 19);
            break;
        case Icons::Folder:
            p.drawRect(4, 7, 16, 12);
            p.drawLine(4, 7, 9, 5);
            p.drawLine(9, 5, 12, 7);
            break;
        case Icons::Album:
            p.drawEllipse(QPointF(12, 12), 8, 8);
            p.drawEllipse(QPointF(12, 12), 2.5, 2.5);
            break;
        case Icons::Artist:
            p.drawEllipse(QPointF(12, 8), 3.5, 3.5);
            p.drawArc(5, 13, 14, 10, 0, 180 * 16);
            break;
        case Icons::Playlist:
            p.drawLine(5, 7, 15, 7);
            p.drawLine(5, 12, 15, 12);
            p.drawLine(5, 17, 12, 17);
            p.drawLine(17, 13, 17, 19);
            p.drawLine(14, 16, 20, 16);
            break;
        case Icons::MusicNote:
            p.drawLine(10, 16, 10, 6);
            p.drawLine(10, 6, 18, 4);
            p.drawLine(18, 4, 18, 14);
            p.setBrush(c);
            p.drawEllipse(QPointF(8, 17), 2.5, 2.0);
            p.drawEllipse(QPointF(16, 15), 2.5, 2.0);
            break;
        case Icons::Queue:
            p.drawLine(4, 7, 16, 7);
            p.drawLine(4, 12, 16, 12);
            p.drawLine(4, 17, 13, 17);
            p.setPen(Qt::NoPen); p.setBrush(c);
            {
                QPainterPath tp; tp.moveTo(16, 14); tp.lineTo(21, 17); tp.lineTo(16, 20); tp.closeSubpath();
                p.drawPath(tp);
            }
            break;
        case Icons::Volume:
        case Icons::VolumeMute: {
            QPainterPath sp;
            sp.moveTo(4, 10); sp.lineTo(8, 10); sp.lineTo(13, 6);
            sp.lineTo(13, 18); sp.lineTo(8, 14); sp.lineTo(4, 14); sp.closeSubpath();
            p.setBrush(c);
            p.drawPath(sp);
            p.setBrush(Qt::NoBrush);
            if (id == Icons::Volume) {
                p.drawArc(13, 8, 5, 8, -45 * 16, 90 * 16);
                p.drawArc(14, 6, 7, 12, -45 * 16, 90 * 16);
            } else {
                p.drawLine(16, 9, 21, 15);
                p.drawLine(21, 9, 16, 15);
            }
            break;
        }
        case Icons::Lock:
            p.drawRect(6, 11, 12, 9);
            p.drawArc(8, 5, 8, 8, 0, 180 * 16);
            break;
        case Icons::Unlock:
            p.drawRect(6, 11, 12, 9);
            p.drawArc(8, 5, 8, 8, 0, 120 * 16);
            break;
        case Icons::ThemeIcon:
            p.drawEllipse(QPointF(12, 12), 7.5, 7.5);
            p.setBrush(c);
            p.drawPie(4, 4, 16, 16, 90 * 16, 180 * 16);
            break;
        case Icons::Rotate:
            p.drawArc(5, 5, 14, 14, 30 * 16, 270 * 16);
            p.drawLine(16, 5, 19, 8);
            p.drawLine(16, 10, 19, 8);
            break;
        case Icons::CoverFlow:
            p.drawRect(8, 5, 8, 14);
            p.drawLine(4, 7, 4, 17);
            p.drawLine(20, 7, 20, 17);
            break;
        case Icons::Check:
            p.drawLine(5, 12, 10, 17);
            p.drawLine(10, 17, 19, 7);
            break;
        case Icons::Plus:
            p.drawLine(12, 5, 12, 19);
            p.drawLine(5, 12, 19, 12);
            break;
        case Icons::Trash:
            p.drawLine(5, 7, 19, 7);
            p.drawLine(9, 5, 15, 5);
            p.drawRect(7, 7, 10, 12);
            p.drawLine(10, 10, 10, 16);
            p.drawLine(14, 10, 14, 16);
            break;
        case Icons::Info:
            p.drawEllipse(QPointF(12, 12), 8, 8);
            p.drawLine(12, 11, 12, 16);
            p.drawPoint(12, 8);
            break;
        case Icons::More:
            p.setPen(Qt::NoPen); p.setBrush(c);
            p.drawEllipse(QPointF(6, 12), 2, 2);
            p.drawEllipse(QPointF(12, 12), 2, 2);
            p.drawEllipse(QPointF(18, 12), 2, 2);
            break;
        case Icons::Dre:
            p.drawLine(4, 16, 8, 12);
            p.drawLine(8, 12, 12, 15);
            p.drawLine(12, 15, 16, 7);
            p.drawLine(16, 7, 20, 10);
            break;
        case Icons::Spatial:
            p.drawEllipse(QPointF(12, 12), 2.5, 2.5);
            p.drawArc(6, 6, 12, 12, -45 * 16, 90 * 16);
            p.drawArc(6, 6, 12, 12, 135 * 16, 90 * 16);
            p.drawArc(3, 3, 18, 18, -45 * 16, 90 * 16);
            p.drawArc(3, 3, 18, 18, 135 * 16, 90 * 16);
            break;
        case Icons::Calibration:
            p.drawArc(5, 6, 14, 12, 0, 180 * 16);
            p.drawRect(4, 12, 3, 6);
            p.drawRect(17, 12, 3, 6);
            break;
        case Icons::Sleep:
            p.drawArc(6, 5, 12, 14, 50 * 16, 230 * 16);
            p.drawArc(9, 6, 10, 12, 70 * 16, 190 * 16);
            break;
        case Icons::MoreVertical:
            p.setPen(Qt::NoPen); p.setBrush(c);
            p.drawEllipse(QPointF(12, 5.5), 2.1, 2.1);
            p.drawEllipse(QPointF(12, 12), 2.1, 2.1);
            p.drawEllipse(QPointF(12, 18.5), 2.1, 2.1);
            break;
        case Icons::Close:
            p.drawLine(6, 6, 18, 18);
            p.drawLine(18, 6, 6, 18);
            break;
        case Icons::ArrowUp:
            p.drawLine(6, 15, 12, 9);
            p.drawLine(12, 9, 18, 15);
            break;
        case Icons::ArrowDown:
            p.drawLine(6, 9, 12, 15);
            p.drawLine(12, 15, 18, 9);
            break;
        case Icons::Reorder:
            p.drawLine(7, 8, 17, 8);
            p.drawLine(7, 12, 17, 12);
            p.drawLine(7, 16, 17, 16);
            break;
    }
}

QPixmap Icons::pixmap(Id id, int sizePx, const QColor &color) {
    if (sizePx < 8) sizePx = 8;
    static QHash<quint64, QPixmap> s_iconCache;
    quint64 k = ((quint64)(quint16)id << 48) | ((quint64)(quint16)sizePx << 32) | (quint64)(quint32)color.rgba();
    QHash<quint64, QPixmap>::const_iterator it = s_iconCache.constFind(k);
    if (it != s_iconCache.constEnd()) return it.value();

    QPixmap pm(sizePx, sizePx);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.scale((qreal)sizePx / 24.0, (qreal)sizePx / 24.0);
    paintVector(p, id, color);
    p.end();
    if (s_iconCache.size() > 256) s_iconCache.clear();
    s_iconCache.insert(k, pm);
    return pm;
}

void Icons::draw(QPainter *p, Id id, const QRect &rect, const QColor &color) {
    if (!p || rect.isEmpty()) return;
    int s = qMin(rect.width(), rect.height());
    QPixmap pm = pixmap(id, s, color);
    int x = rect.x() + (rect.width() - s) / 2;
    int y = rect.y() + (rect.height() - s) / 2;
    p->drawPixmap(x, y, pm);
}

} // namespace cr
