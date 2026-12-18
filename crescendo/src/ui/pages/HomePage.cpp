#include "ui/pages/HomePage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>

namespace cr {

HomePage::HomePage(QWidget *parent) : Page(parent), pressedIdx_(-1) {
    rebuildItems();
}

QString HomePage::breadcrumb() const {
    return trStr(Strings::AppName);
}

void HomePage::rebuildItems() {
    items_.clear();
    Item a;
    a.id = EntryLibrary; a.title = trStr(Strings::NavLibrary);
    a.sub = trStr(Strings::TabSongs) + QLatin1String(" / ") + trStr(Strings::TabAlbums) + QLatin1String(" / ") + trStr(Strings::TabArtists);
    a.icon = Icons::Library; a.accent = true;
    items_.append(a);

    Item b;
    b.id = EntryNowPlaying; b.title = trStr(Strings::NavNowPlaying);
    b.sub = trStr(Strings::EffectsTitle) + QLatin1String(" / ") + trStr(Strings::QueueTitle);
    b.icon = Icons::MusicNote; b.accent = false;
    items_.append(b);

    Item c;
    c.id = EntrySearch; c.title = trStr(Strings::NavSearch);
    c.sub = trStr(Strings::SearchPlaceholder);
    c.icon = Icons::Search; c.accent = false;
    items_.append(c);

    Item d;
    d.id = EntrySettings; d.title = trStr(Strings::NavSettings);
    d.sub = trStr(Strings::SetTheme) + QLatin1String(" / ") + trStr(Strings::SetPlayback) + QLatin1String(" / ") + trStr(Strings::SetLibrary);
    d.icon = Icons::Settings; d.accent = false;
    items_.append(d);

    if (Scale::isLandscape()) {
        Item e;
        e.id = EntryCoverFlow; e.title = trStr(Strings::NavCoverFlow);
        e.sub = trStr(Strings::TabAlbums);
        e.icon = Icons::CoverFlow; e.accent = false;
        items_.append(e);
    }

    // Spec section 13: mood map and analysis generation get first-class
    // entries, they are not buried in a submenu.
    Item f;
    f.id = EntryMoodMap; f.title = QString::fromUtf8("情绪地图");
    f.sub = QString::fromUtf8("按情绪浏览曲目");
    f.icon = Icons::Spatial; f.accent = false;
    items_.append(f);

    Item g;
    g.id = EntryAnalyze; g.title = QString::fromUtf8("生成分析数据");
    g.sub = QString::fromUtf8("情绪 / 推荐 EQ");
    g.icon = Icons::Dre; g.accent = false;
    items_.append(g);
}

void HomePage::relayout() {
    rebuildItems();
    clearLintItems();

    Theme th = Theme::current();
    int m = Scale::edgeMarginPx() + Scale::px(4);
    int gap = Scale::minGapPx();
    int w = width() - 2 * m;
    int h = height() - 2 * m;
    if (w < 40 || h < 40) return;

    bool useTiles = (th.style == Settings::Metro) || Scale::isLandscape();
    if (!useTiles) {
        // Portrait list navigation (Walkman portrait)
        int rowH = qMax(Scale::rowHeightPx(), qMin(Scale::px(82), (h - (items_.size() - 1) * gap) / items_.size()));
        int y = m;
        for (int i = 0; i < items_.size(); ++i) {
            items_[i].rect = QRect(m, y, w, rowH);
            addHitTarget(QString::fromLatin1("Home.Row.%1").arg(i), items_[i].rect, false);
            addTextItem(QString::fromLatin1("Home.Title.%1").arg(i), items_[i].title,
                        items_[i].rect.adjusted(Scale::px(56), Scale::px(6), -Scale::px(12), -rowH / 2),
                        Scale::fontPx(th.fontList), true);
            y += rowH + gap;
        }
    } else {
        // Landscape: 7 entries in 3 columns made three cramped rows. Use a
        // 4th column once the list no longer fits in two rows.
        int cols;
        if (Scale::isLandscape()) cols = (items_.size() > 6) ? 4 : 3;
        else cols = 2;
        int rows = (items_.size() + cols - 1) / cols;
        int cellW = (w - (cols - 1) * gap) / cols;
        int cellH = (h - (rows - 1) * gap) / rows;
        if (cellH < Scale::minTouchPx()) cellH = Scale::minTouchPx();

        for (int i = 0; i < items_.size(); ++i) {
            int r = i / cols;
            int c = i % cols;
            // Let the first tile span 2 columns if portrait 2-col and odd count, or last row fill
            int x = m + c * (cellW + gap);
            int y = m + r * (cellH + gap);
            int tw = cellW;
            if (r == rows - 1 && (items_.size() % cols) != 0 && c == (items_.size() % cols) - 1) {
                int span = cols - c;
                tw = span * cellW + (span - 1) * gap;
            }
            items_[i].rect = QRect(x, y, tw, cellH);
            addHitTarget(QString::fromLatin1("Home.Tile.%1").arg(i), items_[i].rect, false);
            addTextItem(QString::fromLatin1("Home.Title.%1").arg(i), items_[i].title,
                        items_[i].rect.adjusted(Scale::px(12), Scale::px(8), -Scale::px(12), -Scale::px(8)),
                        Scale::fontPx(th.fontList), true);
        }
    }
    update();
}

void HomePage::paintEvent(QPaintEvent *) {
    if (items_.isEmpty() || items_[0].rect.isEmpty()) relayout();
    Theme th = Theme::current();
    QPainter p(this);
    bool metro = (th.style == Settings::Metro);
    p.setRenderHint(QPainter::Antialiasing, !metro);

    int r = Scale::px(th.cardRadiusBase);
    int icoSz = Scale::px(30);

    for (int i = 0; i < items_.size(); ++i) {
        const Item &it = items_[i];
        bool pressed = (pressedIdx_ == i);
        QColor bg = pressed ? th.panelPressed : (it.accent && metro ? th.accent : th.panel);
        QColor fg = (it.accent && metro && !pressed) ? th.accentText : th.text;
        QColor dim = (it.accent && metro && !pressed) ? th.accentText : th.textDim;

        if (metro) {
            p.fillRect(it.rect, bg);
            if (!it.accent || pressed) {
                p.setPen(th.border);
                p.drawRect(it.rect.adjusted(0, 0, -1, -1));
            }
        } else {
            QLinearGradient g(it.rect.topLeft(), it.rect.bottomLeft());
            g.setColorAt(0.0, pressed ? th.panelPressed : th.panelAlt);
            g.setColorAt(1.0, pressed ? th.panelPressed : th.panel);
            p.setPen(th.border);
            p.setBrush(g);
            p.drawRoundedRect(it.rect.adjusted(0, 0, -1, -1), r, r);
        }

        bool listStyle = !metro && !Scale::isLandscape();
        if (listStyle) {
            QRect ir(it.rect.x() + Scale::px(14), it.rect.center().y() - icoSz / 2, icoSz, icoSz);
            Icons::draw(&p, it.icon, ir, it.accent ? th.accent : fg);
            int tx = ir.right() + Scale::px(12);
            QRect tr(tx, it.rect.y() + Scale::px(8), it.rect.right() - tx - Scale::px(10), it.rect.height() / 2);
            QRect sr(tx, tr.bottom(), tr.width(), it.rect.bottom() - tr.bottom() - Scale::px(6));
            QFont f1 = Scale::font(th.fontList, true);
            QFont f2 = Scale::font(th.fontCaption, false);
            p.setFont(f1); p.setPen(fg);
            p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, QFontMetrics(f1).elidedText(it.title, Qt::ElideRight, tr.width()));
            p.setFont(f2); p.setPen(dim);
            p.drawText(sr, Qt::AlignTop | Qt::AlignLeft, QFontMetrics(f2).elidedText(it.sub, Qt::ElideRight, sr.width()));
        } else {
            int pad = Scale::px(12);
            QRect ir(it.rect.x() + pad, it.rect.y() + pad, icoSz, icoSz);
            Icons::draw(&p, it.icon, ir, (it.accent && metro) ? fg : th.accent);

            QFont f1 = Scale::font(th.fontList, true);
            QFontMetrics fm1(f1);
            int titleH = fm1.height() + Scale::px(4);
            QRect tr(it.rect.x() + pad, it.rect.bottom() - pad - titleH, it.rect.width() - 2 * pad, titleH);
            p.setFont(f1);
            p.setPen(fg);
            p.drawText(tr, Qt::AlignVCenter | Qt::AlignLeft, fm1.elidedText(it.title, Qt::ElideRight, tr.width()));
        }
    }
}

void HomePage::mousePressEvent(QMouseEvent *e) {
    pressedIdx_ = -1;
    for (int i = 0; i < items_.size(); ++i) {
        if (items_[i].rect.contains(e->pos())) {
            pressedIdx_ = i;
            break;
        }
    }
    update();
}

void HomePage::mouseReleaseEvent(QMouseEvent *e) {
    int prev = pressedIdx_;
    pressedIdx_ = -1;
    update();
    if (prev >= 0 && prev < items_.size() && items_[prev].rect.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit entryActivated((int)items_[prev].id);
    }
}

StubPage::StubPage(const QString &id, const QString &crumb, const QString &desc, QWidget *parent)
    : Page(parent), id_(id), crumb_(crumb), desc_(desc) {}

void StubPage::relayout() {
    clearLintItems();
    Theme th = Theme::current();
    int m = Scale::edgeMarginPx() + Scale::px(8);
    addTextItem(QLatin1String("Stub.Title"), crumb_,
                QRect(m, m, width() - 2 * m, Scale::px(44)), Scale::fontPx(th.fontTitle), true);
    update();
}

void StubPage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    int m = Scale::edgeMarginPx() + Scale::px(8);
    QFont ft = Scale::font(th.fontTitle, true);
    QFont fs = Scale::font(th.fontSub, false);
    p.setFont(ft);
    p.setPen(th.accent);
    p.drawText(QRect(m, m, width() - 2 * m, Scale::px(44)), Qt::AlignLeft | Qt::AlignVCenter, crumb_);
    p.setFont(fs);
    p.setPen(th.textDim);
    p.drawText(QRect(m, m + Scale::px(52), width() - 2 * m, height() - 2 * m - Scale::px(52)),
               Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, desc_);
}

} // namespace cr
