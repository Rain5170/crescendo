#include "ui/widgets/IdleOverlay.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "audio/AudioEngine.h"
#include "library/CoverCache.h"
#include "library/Lrc.h"
#include "core/AppStrings.h"
#include "core/Settings.h"
#include <QMouseEvent>
#include <QPainter>
#include <math.h>

namespace cr {

namespace {
// A recorder-style meter: 40 fine steps, calibrated from -48 dBFS to 0 dBFS.
enum { kSegments = 40, kMeterRows = 2, kMinDb = -48 };

// Fixed VU colours (opaque for zero alpha-blend cost on ARM11). Constructed
// once; the painter only receives references.
const QColor &segColor(int i) {
    static const QColor kGreen(58, 196, 122);
    static const QColor kAmber(233, 190, 70);
    static const QColor kRed(228, 74, 58);
    if (i < 30) return kGreen;
    if (i < 38) return kAmber;
    return kRed;
}

static bool g_vuLutReady = false;
static quint8 g_segLut[256];
static double g_dbLut[256];

static void ensureVuLut() {
    if (g_vuLutReady) return;
    g_segLut[0] = g_segLut[1] = 0;
    g_dbLut[0] = g_dbLut[1] = (double)kMinDb;
    const double span = 0.0 - (double)kMinDb;
    for (int i = 2; i < 256; ++i) {
        double db = 20.0 * log10((double)i / 255.0);
        if (db < (double)kMinDb) db = (double)kMinDb;
        if (db > 0.0) db = 0.0;
        g_dbLut[i] = db;
        int seg = (int)((db - (double)kMinDb) / span * (double)kSegments + 0.5);
        g_segLut[i] = (quint8)qBound(0, seg, (int)kSegments);
    }
    g_vuLutReady = true;
}

inline quint32 packColor(const QColor &c) {
    return (quint32)c.rgb() ^ ((quint32)c.alpha() << 24);
}
} // namespace

IdleOverlay::IdleOverlay(QWidget *parent)
    : QWidget(parent),
      engine_(0),
      coverDirty_(false),
      lrcDirty_(false),
      lrcActive_(-1),
      coverPx_(0),
      styleKey_(0),
      barLeft_(0),
      segW_(4),
      segGap_(1),
      rowH_(9),
      rowGap_(3),
      scaleTopY_(0),
      peakL_(0),
      peakR_(0),
      levelL_(0),
      levelR_(0),
      maxDbL_((double)kMinDb),
      maxDbR_((double)kMinDb),
      maxDbTenthCached_(0x7FFFFFFF),
      phase_(0),
      idleTicks_(0),
      timer_(new QTimer(this)) {
    timer_->setInterval(1000);
    connect(timer_, SIGNAL(timeout()), this, SLOT(onTick()));
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    hide();
}

void IdleOverlay::setEngine(AudioEngine *engine) {
    if (engine_) disconnect(engine_, 0, this, 0);
    engine_ = engine;
    if (engine_) {
        connect(engine_, SIGNAL(stateChanged(int)), this, SLOT(onEngineStateChanged()));
    }
}

void IdleOverlay::onEngineStateChanged() {
    idleTicks_ = 0;
    if (isVisible()) applyTickRate();
}

void IdleOverlay::nudge() {
    idleTicks_ = 0;
    if (isVisible()) applyTickRate();
}

void IdleOverlay::setTrackInfo(const QString &title, const QString &artist, const QString &albumKey) {
    bool changed = (title_ != title || artist_ != artist || albumKey_ != albumKey);
    title_ = title;
    artist_ = artist;
    if (albumKey_ != albumKey) {
        albumKey_ = albumKey;
        coverScaled_ = QPixmap();
        coverDirty_ = true;
    }
    if (changed) {
        bg_ = QPixmap();
        if (isVisible()) {
            if (coverDirty_) refreshCover();
            rebuildBackground();
            update();
        }
    }
}

void IdleOverlay::setTrackPath(const QString &path) {
    if (path == currentPath_) return;
    currentPath_ = path;
    lrcLines_.clear();
    lrcActive_ = -1;
    lrcDirty_ = !path.isEmpty();
    bg_ = QPixmap();
    if (isVisible()) {
        if (lrcDirty_) {
            QString lrc = LrcParser::findSidecarLrc(currentPath_);
            if (!lrc.isEmpty()) lrcLines_ = LrcParser::parseFile(lrc);
            lrcDirty_ = false;
        }
        rebuildBackground();
        update();
    }
}

void IdleOverlay::refreshCover() {
    coverDirty_ = false;
    int sz = Scale::px(Scale::isLandscape() ? 150 : 180);
    if (sz < 64) sz = 64;
    if (albumKey_.isEmpty()) {
        coverScaled_ = CoverCache::instance().getPixmap(QLatin1String("idle"), sz);
    } else {
        coverScaled_ = CoverCache::instance().getPixmap(albumKey_, sz);
    }
    coverPx_ = sz;
}

void IdleOverlay::startIdle() {
    ensureVuLut();
    if (parentWidget()) setGeometry(0, 0, parentWidget()->width(), parentWidget()->height());
    if (coverDirty_ || coverScaled_.isNull()) refreshCover();
    if (lrcDirty_) {
        lrcDirty_ = false;
        lrcLines_.clear();
        if (!currentPath_.isEmpty()) {
            QString lrc = LrcParser::findSidecarLrc(currentPath_);
            if (!lrc.isEmpty()) lrcLines_ = LrcParser::parseFile(lrc);
        }
    }
    rebuildBackground();
    idleTicks_ = 0;
    levelL_ = levelR_ = 0;
    maxDbL_ = maxDbR_ = (double)kMinDb;
    if (engine_) engine_->setMetersActive(true);
    applyTickRate();
    show();
    raise();
    update();
}

void IdleOverlay::applyTickRate() {
    bool playing = engine_ && engine_->state() == AudioEngine::Playing;
    int interval = playing ? (Settings::instance().performanceMode ? 90 : 60) : 1000;
    if (timer_->interval() != interval || !timer_->isActive()) {
        timer_->start(interval);
    }
}

void IdleOverlay::stopIdle() {
    timer_->stop();
    if (engine_) engine_->setMetersActive(false);
    idleTicks_ = 0;
    levelL_ = levelR_ = 0;
    maxDbL_ = maxDbR_ = (double)kMinDb;
    hide();
}

void IdleOverlay::onTick() {
    if (!isVisible()) {
        timer_->stop();
        return;
    }
    if (AudioEngine::audioStarved()) return;
    bool playing = engine_ && engine_->state() == AudioEngine::Playing;
    if (playing) {
        idleTicks_ = 0;
    } else if (++idleTicks_ > 20) {
        timer_->stop();
        return;
    }
    applyTickRate();

    int l = 0, r = 0;
    bool real = playing && engine_ && engine_->copyLevels(&l, &r);
    if (playing && !real) {
        // Hardware path (AAC/WMA/...) gives us no PCM to measure. Keep the
        // meter alive with a cheap synthetic movement instead of a dead bar.
        ++phase_;
        l = (int)(80 + 70 * sin((double)phase_ * 0.21));
        r = (int)(80 + 70 * sin((double)phase_ * 0.21 + 1.1));
    }

    if (l > levelL_) levelL_ += (l - levelL_ + 1) / 2;
    else             levelL_ -= qMin(levelL_ - l, qMax(2, (levelL_ - l) / 2));
    if (r > levelR_) levelR_ += (r - levelR_ + 1) / 2;
    else             levelR_ -= qMin(levelR_ - r, qMax(2, (levelR_ - r) / 2));
    if (!playing) { levelL_ = 0; levelR_ = 0; }

    // Peak hold: jumps up instantly, falls one step per tick.
    int segL = levelToSegments(levelL_);
    int segR = levelToSegments(levelR_);
    if (segL > peakL_) peakL_ = segL; else if (peakL_ > 0) --peakL_;
    if (segR > peakR_) peakR_ = segR; else if (peakR_ > 0) --peakR_;
    if (!playing) { peakL_ = 0; peakR_ = 0; }

    // Numeric peak read-out (the "real-time maximum level" the spec asks for):
    // instant attack, then a slow fall so the number is readable.
    if (playing) {
        double dbl = levelToDb(levelL_);
        double dbr = levelToDb(levelR_);
        if (dbl > maxDbL_) maxDbL_ = dbl; else maxDbL_ = qMax((double)kMinDb, maxDbL_ - 0.5);
        if (dbr > maxDbR_) maxDbR_ = dbr; else maxDbR_ = qMax((double)kMinDb, maxDbR_ - 0.5);
    } else {
        maxDbL_ = maxDbR_ = (double)kMinDb;
    }

    // Track the active lyric line only while playing; it freezes otherwise.
    if (playing && !lrcLines_.isEmpty() && engine_) {
        lrcActive_ = LrcParser::activeLineIndex(lrcLines_, engine_->positionMs());
    }

    QRect updRect = meterRect_;
    if (!lrcLines_.isEmpty() && !lyricRect_.isEmpty()) updRect = updRect.united(lyricRect_);
    if (!updRect.isEmpty()) update(updRect);
}

void IdleOverlay::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    refreshCover();
    bg_ = QPixmap();
    if (isVisible()) {
        rebuildBackground();
        update();
    }
}

void IdleOverlay::rebuildBackground() {
    if (width() <= 0 || height() <= 0) return;

    Theme th = Theme::current();
    styleKey_ = packColor(th.accent) ^ (packColor(th.bgTop) * 3) ^
                (packColor(th.text) * 5) ^ (packColor(th.panel) * 7);

    bg_ = QPixmap(size());
    QPainter p(&bg_);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (th.hasGradient) {
        QLinearGradient g(0, 0, 0, height());
        g.setColorAt(0.0, QColor(8, 12, 20));
        g.setColorAt(1.0, QColor(14, 22, 34));
        p.fillRect(rect(), g);
    } else {
        p.fillRect(rect(), QColor(10, 14, 22));
    }

    int margin = Scale::edgeMarginPx() + Scale::px(8);
    int covSz = qMin(Scale::px(180), qMin(width(), height()) * 42 / 100);
    if (covSz < 64) covSz = 64;

    int covX = Scale::isLandscape() ? (margin + Scale::px(20)) : ((width() - covSz) / 2);
    int covY = Scale::isLandscape() ? ((height() - covSz) / 2 - Scale::px(16)) : (margin + Scale::px(24));

    // Spec section 11: the halo matches the album cover's dominant colour.
    QColor haloCol = th.accent;
    if (!albumKey_.isEmpty()) {
        QRgb cc = CoverCache::instance().dominantColor(albumKey_);
        if (cc != 0) haloCol = QColor(cc);
    }
    haloCol.setAlpha(70);
    int haloPad = Scale::px(8);
    p.setPen(Qt::NoPen);
    p.setBrush(haloCol);
    p.drawRoundedRect(QRect(covX - haloPad, covY - haloPad, covSz + 2 * haloPad, covSz + 2 * haloPad), 10, 10);

    if (!coverScaled_.isNull()) {
        p.drawPixmap(QRect(covX, covY, covSz, covSz), coverScaled_);
    }

    // ---- Text / lyric block ---------------------------------------------
    int infoX = Scale::isLandscape() ? (covX + covSz + Scale::px(20)) : margin;
    int infoW = Scale::isLandscape() ? qMax(40, width() - margin - infoX) : (width() - 2 * margin);
    int infoY = Scale::isLandscape() ? covY : (covY + covSz + Scale::px(18));
    
    QString t = title_.isEmpty() ? trStr(Strings::NotPlaying) : title_;
    QFont tf = Scale::font(th.fontTitle, true);
    QFontMetrics tfm(tf);
    p.setFont(tf);
    p.setPen(QColor(242, 246, 250));
    p.drawText(QRect(infoX, infoY, infoW, Scale::px(30)),
               Scale::isLandscape() ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter,
               tfm.elidedText(t, Qt::ElideRight, infoW));

    int row2Y = infoY + Scale::px(30);
    int row3Y = infoY + Scale::px(60);
    if (lrcLines_.isEmpty()) {
        // No lyrics: artist goes on the second row.
        if (!artist_.isEmpty()) {
            p.setFont(Scale::font(th.fontSub, false));
            p.setPen(QColor(175, 185, 200));
            p.drawText(QRect(infoX, row2Y, infoW, Scale::px(26)),
                       Scale::isLandscape() ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter,
                       artist_);
        }
        lyricRect_ = QRect();
    } else {
        // Lyrics present: artist sits on the third row, the active line is
        // painted dynamically into lyricRect_ (second row).
        lyricRect_ = QRect(infoX, row2Y, infoW, Scale::px(30));
        if (!artist_.isEmpty()) {
            p.setFont(Scale::font(th.fontSub, false));
            p.setPen(QColor(175, 185, 200));
            p.drawText(QRect(infoX, row3Y, infoW, Scale::px(26)),
                       Scale::isLandscape() ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter,
                       artist_);
        }
    }

    // ---- Recorder-style level scale -------------------------------------
    int meterX, meterW;
    if (Scale::isLandscape()) {
        meterX = covX + covSz + Scale::px(20);
        meterW = qMax(90, width() - margin - meterX);
    } else {
        meterX = margin;
        meterW = qMax(90, width() - 2 * margin);
    }

    rowH_ = qMax(5, Scale::px(9));
    segGap_ = qMax(1, Scale::px(1));
    rowGap_ = qMax(2, Scale::px(3));

    int headerH = Scale::px(18);
    int gutter = Scale::px(12);      // room for the "L"/"R" letters
    int tickGap = Scale::px(3);
    int tickH = Scale::px(4);
    int labelH = Scale::px(13);

    segW_ = qMax(2, (meterW - gutter - (kSegments - 1) * segGap_) / kSegments);
    int barW = segW_ * kSegments + (kSegments - 1) * segGap_;
    meterW = gutter + barW;

    int meterH = headerH + kMeterRows * rowH_ + (kMeterRows - 1) * rowGap_ + tickGap + tickH + labelH;

    // Generous bottom clearance so the printed dB scale is never covered by a
    // status area or clipped by the panel edge (the previously reported bug).
    int bottomClear = Scale::px(34);
    int meterY = height() - bottomClear - meterH;
    if (meterY < Scale::px(8)) meterY = Scale::px(8);

    meterRect_ = QRect(meterX, meterY, meterW, meterH);
    headerRect_ = QRect(meterX, meterY, meterW, headerH);
    barLeft_ = meterX + gutter;
    scaleTopY_ = meterY + headerH + kMeterRows * rowH_ + (kMeterRows - 1) * rowGap_ + tickGap;

    // Panel behind the meter.
    p.setPen(QPen(QColor(255, 255, 255, 26), 1));
    p.setBrush(QColor(255, 255, 255, 12));
    p.drawRoundedRect(meterRect_.adjusted(-Scale::px(5), -Scale::px(4),
                                          Scale::px(5), Scale::px(4)), 4, 4);

    // Static header label (the peak number itself is painted every tick).
    p.setFont(Scale::font(th.fontCaption, false));
    p.setPen(QColor(200, 210, 220, 150));
    p.drawText(QRect(meterX + Scale::px(6), meterY, Scale::px(60), headerH),
               Qt::AlignVCenter | Qt::AlignLeft, QString::fromUtf8("电平"));

    // "L"/"R" letters.
    p.setFont(Scale::font(th.fontCaption, false));
    for (int row = 0; row < kMeterRows; ++row) {
        int y = meterY + headerH + row * (rowH_ + rowGap_);
        p.setPen(QColor(200, 210, 220, 130));
        p.drawText(QRect(meterX + Scale::px(1), y, gutter - Scale::px(2), rowH_),
                   Qt::AlignVCenter | Qt::AlignHCenter, row == 0 ? QLatin1String("L") : QLatin1String("R"));
    }

    // Tick marks for -40 / -30 / -20 / -12 / -6 / -3 / 0 dB, printed once.
    {
        static const int kDbTicks[] = { -40, -30, -20, -12, -6, -3, 0 };
        static const bool kLabeled[] = { true, false, true, true, true, false, true };
        p.setFont(Scale::font(th.fontCaption, false));
        for (int t = 0; t < 7; ++t) {
            int db = kDbTicks[t];
            int idx = (int)((double)(db - kMinDb) / (double)(0 - kMinDb) * kSegments + 0.5);
            int x = barLeft_ + idx * (segW_ + segGap_);
            if (x > barLeft_ + barW) x = barLeft_ + barW;
            p.setPen(QPen(QColor(255, 255, 255, kLabeled[t] ? 90 : 45), 1));
            p.drawLine(x, scaleTopY_, x, scaleTopY_ + (kLabeled[t] ? tickH : tickH / 2));
            if (kLabeled[t]) {
                p.setPen(QColor(200, 210, 220, 150));
                QString lbl = (db == 0) ? QLatin1String("0")
                                        : QString::fromLatin1("-%1").arg(-db);
                p.drawText(QRect(x - Scale::px(12), scaleTopY_ + tickH,
                                 Scale::px(24), labelH),
                           Qt::AlignHCenter | Qt::AlignTop, lbl);
            }
        }
    }

    // Pre-render the 80 unlit translucent segments once into bg_ so drawMeters() is zero-alpha!
    for (int row = 0; row < kMeterRows; ++row) {
        int y = meterY + headerH + row * (rowH_ + rowGap_);
        int x = barLeft_;
        for (int i = 0; i < kSegments; ++i) {
            QColor uc = segColor(i);
            uc.setAlpha(34);
            p.fillRect(x, y, segW_, rowH_, uc);
            x += segW_ + segGap_;
        }
    }

    p.end();
}

void IdleOverlay::drawMeters(QPainter &p) const {
    if (meterRect_.isEmpty()) return;
    p.setRenderHint(QPainter::Antialiasing, false);

    const int levels[2] = { levelL_, levelR_ };
    const int peaks[2] = { peakL_, peakR_ };
    for (int row = 0; row < kMeterRows; ++row) {
        int y = meterRect_.top() + headerRect_.height() + row * (rowH_ + rowGap_);
        int lit = levelToSegments(levels[row]);
        int x = barLeft_;
        for (int i = 0; i < lit; ++i) {
            p.fillRect(x, y, segW_, rowH_, segColor(i));
            x += segW_ + segGap_;
        }
        int pk = qBound(0, peaks[row], (int)kSegments - 1);
        if (pk > 0) {
            int px = barLeft_ + pk * (segW_ + segGap_);
            p.fillRect(px, y, segW_, rowH_, QColor(240, 248, 255));
        }
    }

    // Real-time maximum level read-out (right side of the header row).
    double maxDb = qMax(maxDbL_, maxDbR_);
    p.setFont(Scale::font(Theme::current().fontCaption, true));
    QColor mc = (maxDb > -6.0) ? QColor(228, 74, 58)
                : (maxDb > -12.0) ? QColor(233, 190, 70) : QColor(58, 196, 122);
    p.setPen(mc);
    p.drawText(QRect(meterRect_.left() + Scale::px(6), meterRect_.top(),
                     meterRect_.width() - Scale::px(12), headerRect_.height()),
               Qt::AlignVCenter | Qt::AlignRight, formatMaxDb(maxDb));
}

void IdleOverlay::drawLyric(QPainter &p) const {
    if (lyricRect_.isEmpty() || lrcLines_.isEmpty()) return;
    QString txt;
    if (lrcActive_ >= 0 && lrcActive_ < lrcLines_.size()) {
        txt = lrcLines_[lrcActive_].text;
    }
    Theme th = Theme::current();
    QFont f = Scale::font(th.fontList, true);
    p.setFont(f);
    p.setPen(th.accent);
    QString shown = txt.isEmpty() ? QString::fromUtf8("♫") : txt;
    p.drawText(lyricRect_,
               Scale::isLandscape() ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter,
               QFontMetrics(f).elidedText(shown, Qt::ElideRight, lyricRect_.width()));
}

int IdleOverlay::levelToSegments(int peak255) {
    ensureVuLut();
    return (int)g_segLut[qBound(0, peak255, 255)];
}

double IdleOverlay::levelToDb(int peak255) {
    ensureVuLut();
    return g_dbLut[qBound(0, peak255, 255)];
}

QString IdleOverlay::formatMaxDb(double db) {
    if (db <= (double)kMinDb) return QString::fromUtf8("最大 -- dB");
    return QString::fromUtf8("最大 %1 dB").arg(db, 0, 'f', 1);
}

void IdleOverlay::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    quint32 key = packColor(th.accent) ^ (packColor(th.bgTop) * 3) ^
                  (packColor(th.text) * 5) ^ (packColor(th.panel) * 7);
    if (bg_.isNull() || bg_.size() != size() || key != styleKey_) {
        rebuildBackground();
    }
    QPainter p(this);
    p.drawPixmap(0, 0, bg_);
    drawMeters(p);
    drawLyric(p);
}

void IdleOverlay::mousePressEvent(QMouseEvent *e) {
    e->accept();
}

void IdleOverlay::mouseReleaseEvent(QMouseEvent *e) {
    e->accept();
    stopIdle();
    emit dismissed();
}

void IdleOverlay::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!isVisible()) return;
    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx();
    hits.append(HitTarget(QLatin1String("IdleOverlay.Dismiss"), rect().adjusted(margin, margin, -margin, -margin), false));
    texts.append(TextItem(QLatin1String("IdleOverlay.Title"), title_.isEmpty() ? trStr(Strings::NotPlaying) : title_,
                          QRect(margin, margin, width() - 2 * margin, Scale::px(40)), Scale::fontPx(th.fontTitle), true));
}

} // namespace cr
