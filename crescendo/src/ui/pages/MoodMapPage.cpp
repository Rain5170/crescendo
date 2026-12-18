#include "ui/pages/MoodMapPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "analysis/Mood.h"
#include "library/LibraryIndex.h"

#include <QDateTime>
#include <QFileInfo>
#include <QHash>
#include <QMouseEvent>
#include <QPainter>
#include <QFontMetrics>
#include <QPair>

namespace cr {

namespace {
const int kClusterPx = 9;      // pixel-grid clustering cell
const int kTapRadiusPx = 42;   // generous tap radius
}

MoodMapPage::MoodMapPage(LibraryIndex *lib, QWidget *parent)
    : Page(parent), lib_(lib), landscape_(false), selected_(-1), analyzedCount_(0) {
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    relayout();
}

QString MoodMapPage::breadcrumb() const {
    return QString::fromUtf8("情绪地图");
}

void MoodMapPage::onShown() {
    MoodStore::instance().load();
    analyzedCount_ = MoodStore::instance().count();
    relayout();
    update();
}

void MoodMapPage::relayout() {
    clearLintItems();
    landscape_ = Scale::isLandscape();

    const int margin = Scale::edgeMarginPx() + Scale::px(4);
    const int gap = Scale::px(8);              // generic inter-module gap
    const int w = qMax(40, width() - 2 * margin);
    const int titleH = Scale::px(30);
    titleRect_ = QRect(margin, margin, w, titleH);

    const int axisLeft = Scale::px(34);
    const int axisBottom = Scale::px(26);
    const int contentTop = titleRect_.bottom() + gap;
    const int actionH = Scale::minTouchPx();

    if (landscape_) {
        const int sideW = qBound(Scale::px(150), w * 36 / 100, Scale::px(280));
        const int sideGap = Scale::px(10);
        const int mapW = qMax(Scale::px(120), w - sideW - sideGap - axisLeft);
        const int mapH = qMax(Scale::px(90), height() - contentTop - axisBottom - margin);

        mapRect_ = QRect(margin + axisLeft, contentTop, mapW, mapH);
        sideRect_ = QRect(mapRect_.right() + sideGap, contentTop, sideW,
                          qMax(Scale::px(90), height() - contentTop - margin));

        // Legend: 2 columns x 2 rows in landscape; height derived from text metrics.
        const int legendRows = (Mood::ChannelCount + 1) / 2;
        const int legendChipH = Scale::px(26);
        const int legendGap = Scale::px(4);
        const int legendH = legendRows * legendChipH + (legendRows - 1) * legendGap;
        legendRect_ = QRect(sideRect_.left(), sideRect_.top(), sideRect_.width(), legendH);

        actionRect_ = QRect(sideRect_.left() + Scale::px(6), sideRect_.bottom() - actionH,
                            sideRect_.width() - Scale::px(12), actionH);
        // Info card takes all space between legend and action, with explicit gaps.
        const int infoTop = legendRect_.bottom() + gap;
        const int infoH = actionRect_.top() - gap - infoTop;
        infoRect_ = QRect(sideRect_.left() + Scale::px(6), infoTop,
                          sideRect_.width() - Scale::px(12), qMax(Scale::px(60), infoH));
    } else {
        // Portrait legend: 4 chips in one row, each chip must fit the shortest label.
        const int legendH = Scale::px(28);
        legendRect_ = QRect(margin, contentTop, w, legendH);

        const int mapTop = legendRect_.bottom() + gap;
        // Info card: dynamic height from its content (measured with actual fonts).
        const int infoH = infoCardHeight(w);
        const int mapH = height() - mapTop - axisBottom - gap - infoH - gap - actionH - gap - margin;
        mapRect_ = QRect(margin + axisLeft, mapTop, w - axisLeft, qMax(Scale::px(90), mapH));

        infoRect_ = QRect(margin, mapRect_.bottom() + axisBottom + gap, w, infoH);
        actionRect_ = QRect(margin, infoRect_.bottom() + gap, w, actionH);
        sideRect_ = QRect();
    }

    addHitTarget(QLatin1String("MoodMap.Plane"), mapRect_, false);
    addHitTarget(QLatin1String("MoodMap.Action"), actionRect_, false);
    addHitTarget(QLatin1String("MoodMap.Info"), infoRect_, false);

    QString selectedPath;
    if (selected_ >= 0 && selected_ < clusters_.size() && !clusters_[selected_].pointIndices.isEmpty()) {
        int pi = clusters_[selected_].pointIndices.first();
        const QVector<MoodPoint> &pts = MoodStore::instance().points();
        if (pi >= 0 && pi < pts.size()) selectedPath = pts[pi].path;
    }
    bg_ = QPixmap();
    rebuildClusters();
    if (!selectedPath.isEmpty()) {
        const QVector<MoodPoint> &pts = MoodStore::instance().points();
        for (int ci = 0; ci < clusters_.size() && selected_ < 0; ++ci) {
            const QVector<int> &idxs = clusters_[ci].pointIndices;
            for (int j = 0; j < idxs.size(); ++j) {
                int pi = idxs[j];
                if (pi >= 0 && pi < pts.size() && pts[pi].path == selectedPath) {
                    selected_ = ci;
                    break;
                }
            }
        }
    }
    update();
}

// Height required by the info card given its width. Mirrors drawInfo().
int MoodMapPage::infoCardHeight(int w) const {
    Theme th = Theme::current();
    const int pad = Scale::px(10);
    const int inner = qMax(40, w - 2 * pad);
    const int lineGap = Scale::px(6);
    int h = 2 * pad;

    if (selected_ < 0 || selected_ >= clusters_.size()) {
        // Empty-state message: 3 wrapped lines at fontList.
        QFont f = Scale::font(th.fontList, false);
        QFontMetrics fm(f);
        QString msg = QString::fromUtf8("已分析 %1 首\n点选散点查看，\n再点一次随机播放该点全部曲目").arg(analyzedCount_);
        h += fm.boundingRect(QRect(0, 0, inner, 0), Qt::AlignLeft | Qt::TextWordWrap, msg).height();
        return h;
    }
    const Cluster &c = clusters_[selected_];
    // channel chip
    h += Scale::px(20) + lineGap;
    // title (single line, elided)
    h += QFontMetrics(Scale::font(th.fontList, true)).height() + lineGap;
    // artist (optional)
    QString artist;
    if (lib_ && !c.pointIndices.isEmpty()) {
        const QVector<MoodPoint> &pts = MoodStore::instance().points();
        int pi = c.pointIndices.first();
        if (pi >= 0 && pi < pts.size()) {
            int ti = lib_->findTrack(pts[pi].path, 0);
            if (ti >= 0) artist = lib_->trackAt(ti).displayArtist();
        }
    }
    if (!artist.isEmpty()) h += QFontMetrics(Scale::font(th.fontSub, false)).height() + lineGap;
    // meta line
    h += QFontMetrics(Scale::font(th.fontCaption, false)).height() + lineGap;
    // play hint (may wrap to 2 lines on narrow cards)
    QString hint = QString::fromUtf8("点按此处：随机播放本点 %1 首").arg(c.count);
    h += QFontMetrics(Scale::font(th.fontCaption, true))
             .boundingRect(QRect(0, 0, inner, 0), Qt::AlignLeft | Qt::TextWordWrap, hint).height();
    return h;
}

void MoodMapPage::rebuildBackground() {
    if (mapRect_.width() <= 0 || mapRect_.height() <= 0) return;
    Theme th = Theme::current();
    bg_ = QPixmap(mapRect_.size());
    bg_.fill(th.panel);
    QPainter p(&bg_);
    p.setRenderHint(QPainter::Antialiasing, false);

    const int cell = 6;
    for (int y = 0; y < mapRect_.height(); y += cell) {
        double v = 1.0 - (double)y / (double)mapRect_.height();
        for (int x = 0; x < mapRect_.width(); x += cell) {
            double u = (double)x / (double)mapRect_.width();
            int ch = Mood::channelFor(u, v);
            QColor c = Mood::channelColor(ch);
            c.setAlpha(34);
            p.fillRect(x, y, cell, cell, c);
        }
    }

    p.setPen(QPen(th.border, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(0, 0, mapRect_.width() - 1, mapRect_.height() - 1);
    for (int i = 1; i < 4; ++i) {
        int gx = mapRect_.width() * i / 4;
        int gy = mapRect_.height() * i / 4;
        p.setPen(QPen(th.border, 1, Qt::DotLine));
        p.drawLine(gx, 0, gx, mapRect_.height());
        p.drawLine(0, gy, mapRect_.width(), gy);
    }
}

void MoodMapPage::rebuildClusters() {
    clusters_.clear();
    selected_ = -1;
    const QVector<MoodPoint> &pts = MoodStore::instance().points();
    if (mapRect_.width() <= 0 || mapRect_.height() <= 0) return;

    QHash<QPair<int, int>, int> cellIndex;
    for (int i = 0; i < pts.size(); ++i) {
        const MoodPoint &m = pts[i];
        int x = mapRect_.left() + qBound(0, m.valence, 1000) * (mapRect_.width() - 1) / 1000;
        int y = mapRect_.bottom() - qBound(0, m.arousal, 1000) * (mapRect_.height() - 1) / 1000;
        int cx = (x - mapRect_.left()) / kClusterPx;
        int cy = (y - mapRect_.top()) / kClusterPx;
        QPair<int, int> key(cx, cy);
        int idx = cellIndex.value(key, -1);
        if (idx >= 0) {
            clusters_[idx].count++;
            clusters_[idx].pointIndices.append(i);
        } else {
            Cluster c;
            c.px = QPoint(mapRect_.left() + cx * kClusterPx + kClusterPx / 2,
                          mapRect_.top() + cy * kClusterPx + kClusterPx / 2);
            c.count = 1;
            c.channel = m.channel;
            c.pointIndices.append(i);
            cellIndex.insert(key, clusters_.size());
            clusters_.append(c);
        }
    }
}

int MoodMapPage::clusterAt(const QPoint &p) const {
    int best = -1;
    int bestD = kTapRadiusPx * kTapRadiusPx;
    for (int i = 0; i < clusters_.size(); ++i) {
        int dx = clusters_[i].px.x() - p.x();
        int dy = clusters_[i].px.y() - p.y();
        int d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

QStringList MoodMapPage::clusterPaths(int idx) const {
    QStringList out;
    if (idx < 0 || idx >= clusters_.size()) return out;
    const QVector<MoodPoint> &pts = MoodStore::instance().points();
    const QVector<int> &idxs = clusters_[idx].pointIndices;
    for (int k = 0; k < idxs.size(); ++k) {
        int pi = idxs[k];
        if (pi >= 0 && pi < pts.size() && !pts[pi].path.isEmpty())
            out << pts[pi].path;
    }
    return out;
}

void MoodMapPage::triggerPlay(int idx) {
    QStringList paths = clusterPaths(idx);
    if (!paths.isEmpty()) emit playClusterRequested(paths);
}

void MoodMapPage::drawLegend(QPainter &p, const QRect &area) const {
    Theme th = Theme::current();
    const int gap = Scale::px(4);
    const int n = Mood::ChannelCount;
    QFont f = Scale::font(th.fontSub, true);
    QFontMetrics fm(f);

    int cols, rows;
    if (landscape_) { cols = 2; rows = (n + cols - 1) / cols; }
    else            { cols = n; rows = 1; }

    const int chipW = (area.width() - (cols - 1) * gap) / cols;
    const int chipH = (area.height() - (rows - 1) * gap) / rows;
    const int dot = qMax(Scale::px(7), 6);
    const int dotCx = Scale::px(9);                       // dot centre from chip left
    const int textLeft = dotCx + dot / 2 + Scale::px(6); // text starts after dot + gap
    const int textRightPad = Scale::px(6);

    for (int i = 0; i < n; ++i) {
        int r = i / cols;
        int c = i % cols;
        QRect chip(area.left() + c * (chipW + gap), area.top() + r * (chipH + gap), chipW, chipH);
        QColor col = Mood::channelColor(i);
        QColor chipBg = col;
        chipBg.setAlpha(40);
        p.setPen(QPen(col, 1));
        p.setBrush(chipBg);
        int cr = qMin(chipH / 2, Scale::px(10));
        p.drawRoundedRect(chip, cr, cr);

        p.setBrush(col);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPoint(chip.left() + dotCx, chip.center().y()), dot / 2, dot / 2);

        QString shortName = Mood::channelName(i).section(QLatin1Char(' '), 0, 0);
        p.setFont(f);
        p.setPen(th.text);
        const int avail = chip.width() - textLeft - textRightPad;
        p.drawText(QRect(chip.left() + textLeft, chip.top(), qMax(1, avail), chip.height()),
                   Qt::AlignVCenter | Qt::AlignLeft,
                   fm.elidedText(shortName, Qt::ElideRight, qMax(1, avail)));
    }
}

void MoodMapPage::drawInfo(QPainter &p, const QRect &area) const {
    Theme th = Theme::current();
    int cardRad = Scale::px(th.cardRadiusBase);
    QColor cardBg = th.panel;
    cardBg.setAlpha(210);
    p.setPen(QPen(th.border, 1));
    p.setBrush(cardBg);
    if (cardRad > 0) p.drawRoundedRect(area, cardRad, cardRad);
    else p.drawRect(area);

    const int pad = Scale::px(10);
    const int lineGap = Scale::px(6);
    QRect inner = area.adjusted(pad, pad, -pad, -pad);

    if (selected_ < 0 || selected_ >= clusters_.size()) {
        p.setFont(Scale::font(th.fontList, false));
        p.setPen(th.textDim);
        QString msg = QString::fromUtf8("已分析 %1 首\n点选散点查看，\n再点一次随机播放该点全部曲目")
                          .arg(analyzedCount_);
        p.drawText(inner, Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, msg);
        return;
    }

    const Cluster &c = clusters_[selected_];
    const QVector<MoodPoint> &pts = MoodStore::instance().points();
    QString name, artist;
    int valence = 500, arousal = 500;
    if (!c.pointIndices.isEmpty()) {
        int pi = c.pointIndices.first();
        if (pi >= 0 && pi < pts.size()) {
            const MoodPoint &m = pts[pi];
            name = QFileInfo(m.path).completeBaseName();
            valence = m.valence;
            arousal = m.arousal;
            if (lib_) {
                int ti = lib_->findTrack(m.path, 0);
                if (ti >= 0) {
                    const TrackInfo &t = lib_->trackAt(ti);
                    name = t.displayTitle();
                    artist = t.displayArtist();
                }
            }
        }
    }

    int y = inner.top();

    // Channel chip.
    QString chName = Mood::channelName(c.channel);
    QFont cf = Scale::font(th.fontCaption, true);
    QFontMetrics cfm(cf);
    int chipH = cfm.height() + Scale::px(4);
    int chipW = qMin(inner.width(), cfm.width(chName) + Scale::px(16));
    QRect chip(inner.left(), y, chipW, chipH);
    QColor col = Mood::channelColor(c.channel);
    QColor chipBg = col; chipBg.setAlpha(48);
    p.setPen(QPen(col, 1)); p.setBrush(chipBg);
    p.drawRoundedRect(chip, chipH / 2, chipH / 2);
    p.setFont(cf); p.setPen(th.text);
    p.drawText(chip, Qt::AlignCenter, chName);
    y += chipH + lineGap;

    // Title.
    QFont tf = Scale::font(th.fontList, true);
    QFontMetrics tfm(tf);
    p.setFont(tf);
    p.setPen(th.text);
    p.drawText(QRect(inner.left(), y, inner.width(), tfm.height()), Qt::AlignVCenter | Qt::AlignLeft,
               tfm.elidedText(name, Qt::ElideRight, inner.width()));
    y += tfm.height() + lineGap;

    // Artist.
    if (!artist.isEmpty()) {
        QFont af = Scale::font(th.fontSub, false);
        QFontMetrics afm(af);
        p.setFont(af);
        p.setPen(th.textDim);
        p.drawText(QRect(inner.left(), y, inner.width(), afm.height()), Qt::AlignVCenter | Qt::AlignLeft,
                   afm.elidedText(artist, Qt::ElideRight, inner.width()));
        y += afm.height() + lineGap;
    }

    // Meta line.
    QFont mf = Scale::font(th.fontCaption, false);
    QFontMetrics mfm(mf);
    p.setFont(mf);
    p.setPen(th.textDim);
    QString meta = QString::fromUtf8("V%1 · A%2 · 本点 %3 首")
                       .arg(valence / 10).arg(arousal / 10).arg(c.count);
    p.drawText(QRect(inner.left(), y, inner.width(), mfm.height()), Qt::AlignVCenter | Qt::AlignLeft, meta);
    y += mfm.height() + lineGap;

    // Play hint (only if there is room for at least one line).
    QFont hf = Scale::font(th.fontCaption, true);
    QFontMetrics hfm(hf);
    if (inner.bottom() - y >= hfm.height()) {
        p.setFont(hf);
        p.setPen(th.accent);
        p.drawText(QRect(inner.left(), y, inner.width(), inner.bottom() - y),
                   Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap,
                   QString::fromUtf8("点按此处：随机播放本点 %1 首").arg(c.count));
    }
}

void MoodMapPage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), th.bg);

    p.setFont(Scale::font(th.fontTitle, true));
    p.setPen(th.text);
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignLeft,
               QString::fromUtf8("情绪地图 · Mood / Tempo"));

    drawLegend(p, legendRect_);

    if (bg_.isNull() || bg_.size() != mapRect_.size()) rebuildBackground();

    if (analyzedCount_ == 0) {
        p.setPen(QPen(th.border, 1, Qt::DashLine));
        p.setBrush(QColor(255, 255, 255, 6));
        int rad = Scale::px(th.cardRadiusBase);
        p.drawRoundedRect(mapRect_, rad, rad);
        p.setFont(Scale::font(th.fontTitle, true));
        p.setPen(th.text);
        p.drawText(QRect(mapRect_.left(), mapRect_.top() + mapRect_.height() / 2 - Scale::px(44),
                         mapRect_.width(), Scale::px(30)),
                   Qt::AlignHCenter | Qt::AlignVCenter, QString::fromUtf8("还没有分析数据"));
        p.setFont(Scale::font(th.fontList, false));
        p.setPen(th.textDim);
        p.drawText(QRect(mapRect_.left() + Scale::px(10), mapRect_.top() + mapRect_.height() / 2 - Scale::px(12),
                         mapRect_.width() - Scale::px(20), Scale::px(44)),
                   Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   QString::fromUtf8("生成后，每首曲目都会按情绪与节奏在这里显示一个坐标"));

        p.setPen(th.border);
        p.setBrush(th.accent);
        if (rad > 0) p.drawRoundedRect(actionRect_, rad, rad);
        else p.drawRect(actionRect_);
        p.setPen(th.accentText);
        p.setFont(Scale::font(th.fontList, true));
        p.drawText(actionRect_, Qt::AlignCenter, QString::fromUtf8("立即生成分析数据"));
        return;
    }

    p.drawPixmap(mapRect_.topLeft(), bg_);

    // Frame + axis arrows.
    p.setPen(QPen(th.border, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(mapRect_);
    int arrow = Scale::px(5);
    p.setPen(Qt::NoPen);
    p.setBrush(th.textDim);
    QPolygon rightArrow;
    rightArrow << QPoint(mapRect_.right() + Scale::px(3), mapRect_.bottom())
               << QPoint(mapRect_.right() - arrow, mapRect_.bottom() - arrow)
               << QPoint(mapRect_.right() - arrow, mapRect_.bottom() + arrow);
    p.drawPolygon(rightArrow);
    QPolygon upArrow;
    upArrow << QPoint(mapRect_.left(), mapRect_.top() - Scale::px(3))
            << QPoint(mapRect_.left() - arrow, mapRect_.top() + arrow)
            << QPoint(mapRect_.left() + arrow, mapRect_.top() + arrow);
    p.drawPolygon(upArrow);

    // Scatter.
    for (int i = 0; i < clusters_.size(); ++i) {
        const Cluster &c = clusters_[i];
        QColor col = Mood::channelColor(c.channel);
        int r = (c.count > 12) ? 5 : (c.count > 4 ? 4 : 3);
        if (i == selected_) {
            p.setPen(QPen(QColor(255, 255, 255, 230), 2));
            p.setBrush(col);
            p.drawEllipse(c.px, r + 3, r + 3);
        } else {
            p.setPen(QPen(QColor(255, 255, 255, 120), 1));
            p.setBrush(col);
            p.drawEllipse(c.px, r, r);
        }
    }

    // Axis labels.
    p.setFont(Scale::font(th.fontList, false));
    p.setPen(th.text);
    p.drawText(QRect(mapRect_.left(), mapRect_.bottom() + Scale::px(6), mapRect_.width(), Scale::px(20)),
               Qt::AlignHCenter | Qt::AlignTop, QString::fromUtf8("情绪 Valence  低 → 高"));
    p.save();
    p.translate(Scale::px(18), mapRect_.center().y());
    p.rotate(-90);
    p.drawText(QRect(-mapRect_.height() / 2, -Scale::px(12), mapRect_.height(), Scale::px(20)),
               Qt::AlignCenter, QString::fromUtf8("节奏 Arousal  低 → 高"));
    p.restore();

    drawInfo(p, infoRect_);

    // Bottom action / hint row.
    if (landscape_ || selected_ >= 0) {
        p.setFont(Scale::font(th.fontCaption, false));
        p.setPen(th.textDim);
        p.drawText(actionRect_, Qt::AlignCenter,
                   selected_ >= 0 ? QString::fromUtf8("再点一次散点 = 随机播放该点全部曲目")
                                  : QString::fromUtf8("点选一个散点查看曲目"));
    } else {
        p.setFont(Scale::font(th.fontCaption, false));
        p.setPen(th.textDim);
        p.drawText(actionRect_, Qt::AlignCenter,
                   QString::fromUtf8("点选一个散点查看曲目 · 再点一次随机播放该点全部曲目"));
    }
}

void MoodMapPage::mousePressEvent(QMouseEvent *e) {
    if (analyzedCount_ == 0) {
        if (actionRect_.contains(e->pos())) emit requestAnalyze();
        return;
    }
    // Tapping the info card (or its "play" hint) plays the selected cluster.
    if (selected_ >= 0 && infoRect_.contains(e->pos())) {
        triggerPlay(selected_);
        return;
    }
    if (!mapRect_.contains(e->pos())) return;
    int idx = clusterAt(e->pos());
    if (idx < 0) { selected_ = -1; update(); return; }
    if (idx == selected_) {
        triggerPlay(idx);
        return;
    }
    selected_ = idx;
    update();
}

void MoodMapPage::mouseReleaseEvent(QMouseEvent *e) {
    Q_UNUSED(e);
}

void MoodMapPage::resizeEvent(QResizeEvent *e) {
    Page::resizeEvent(e);
    relayout();
}

} // namespace cr
