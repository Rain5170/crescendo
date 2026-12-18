#include "ui/pages/AnalyzePage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "analysis/Mood.h"
#include "core/Log.h"

#include <QApplication>
#include <QFileInfo>
#include <QMouseEvent>
#include <QPainter>
#include <QTime>

namespace cr {

namespace {
QString humanEta(double seconds) {
    if (seconds <= 0.0) return QString::fromUtf8("估算中");
    int s = (int)(seconds + 0.5);
    if (s < 60) return QString::fromUtf8("约 %1 秒").arg(s);
    int m = s / 60;
    if (m < 60) return QString::fromUtf8("约 %1 分").arg(m);
    return QString::fromUtf8("约 %1 小时 %2 分").arg(m / 60).arg(m % 60);
}
} // namespace

AnalyzePage::AnalyzePage(const QStringList &paths, QWidget *parent)
    : Page(parent), paths_(paths), index_(0), okCount_(0), failedCount_(0),
      running_(true), cancelRequested_(false), pressedCancel_(false),
      doneVisible_(false), canceledFlag_(false), timer_(new QTimer(this)), avgSecPerFile_(0.0) {
    timer_->setSingleShot(true);
    connect(timer_, SIGNAL(timeout()), this, SLOT(onTick()));
    clock_.start();
    relayout();
    if (qApp) qApp->installEventFilter(this);
    timer_->start(5);
}

AnalyzePage::~AnalyzePage() {
    if (qApp) qApp->removeEventFilter(this);
    if (timer_) timer_->stop();
    job_.abort();
}

bool AnalyzePage::eventFilter(QObject *, QEvent *ev) {
    if (ev->type() == QEvent::ApplicationDeactivate) {
        if (timer_ && timer_->isActive()) timer_->stop();
    } else if (ev->type() == QEvent::ApplicationActivate) {
        if (running_ && !doneVisible_ && timer_ && !timer_->isActive()) timer_->start(5);
    }
    return false;
}

QString AnalyzePage::breadcrumb() const {
    return QString::fromUtf8("生成分析数据");
}

void AnalyzePage::onShown() {
    if (running_ && !doneVisible_ && !timer_->isActive()) timer_->start(5);
}

// The card is laid out strictly top-to-bottom and every row gets its own
// rectangle, so no two text lines can ever overlap or be clipped by the
// button (the previously reported "characters too close" bug).
void AnalyzePage::relayout() {
    clearLintItems();
    int margin = Scale::edgeMarginPx() + Scale::px(6);
    int pad = Scale::px(18);

    int titleH = Scale::px(30);
    int barH = Scale::px(14);
    int lineH = Scale::px(26);
    int gap = Scale::px(6);
    int btnH = Scale::minTouchPx();
    int hintH = Scale::px(22);

    int cardH = pad + titleH + Scale::px(12) + barH + Scale::px(14) +
                lineH + gap + lineH + gap + lineH + Scale::px(8) +
                hintH + Scale::px(8) + btnH + pad;

    // Shrink the paddings if the screen is short, but never overlap rows.
    int maxH = height() - 2 * margin;
    if (cardH > maxH) {
        int squeeze = cardH - maxH;
        int newPad = qMax(Scale::px(8), pad - squeeze / 4);
        pad = newPad;
        cardH = pad + titleH + Scale::px(10) + barH + Scale::px(10) +
                lineH + Scale::px(3) + lineH + Scale::px(3) + lineH + Scale::px(4) +
                hintH + Scale::px(4) + btnH + pad;
    }

    cardRect_ = QRect(margin, (height() - cardH) / 2, qMax(60, width() - 2 * margin), cardH);

    int cx = cardRect_.left() + pad;
    int cw = cardRect_.width() - 2 * pad;
    int y = cardRect_.top() + pad;

    titleRect_ = QRect(cx, y, cw, titleH);
    y = titleRect_.bottom() + (pad >= Scale::px(14) ? Scale::px(12) : Scale::px(10));

    barRect_ = QRect(cx, y, cw, barH);
    y = barRect_.bottom() + (pad >= Scale::px(14) ? Scale::px(14) : Scale::px(10));

    countRect_ = QRect(cx, y, cw, lineH);
    y = countRect_.bottom() + (pad >= Scale::px(14) ? gap : Scale::px(3));

    nameRect_ = QRect(cx, y, cw, lineH);
    y = nameRect_.bottom() + (pad >= Scale::px(14) ? gap : Scale::px(3));

    statsRect_ = QRect(cx, y, cw, lineH);
    y = statsRect_.bottom() + (pad >= Scale::px(14) ? Scale::px(8) : Scale::px(4));

    hintRect_ = QRect(cx, y, cw, hintH);
    y = hintRect_.bottom() + (pad >= Scale::px(14) ? Scale::px(8) : Scale::px(4));

    int bw = qMax(Scale::minTouchPx() * 2, Scale::px(150));
    cancelRect_ = QRect(cardRect_.left() + (cardRect_.width() - bw) / 2, y, bw, btnH);

    addHitTarget(QLatin1String("Analyze.Cancel"), cancelRect_, false);
    update();
}

void AnalyzePage::onTick() {
    if (!running_ || doneVisible_) return;

    if (cancelRequested_) { finishAll(true); return; }
    if (index_ >= paths_.size()) { finishAll(false); return; }

    QTime budget;
    budget.start();
    while (budget.elapsed() < 40) {
        if (!job_.isValid()) {
            if (index_ >= paths_.size()) { finishAll(false); return; }
            currentName_ = QFileInfo(paths_[index_]).fileName();
            if (!job_.begin(paths_[index_])) {
                ++failedCount_;
                ++index_;
                update();
                continue;
            }
            update();
            continue;
        }

        if (job_.step()) continue;

        if (job_.isDone()) {
            MoodPoint p = job_.result();
            MoodStore::instance().upsert(p);
            MoodStore::instance().appendTo(p);
            ++okCount_;
        } else {
            ++failedCount_;
        }
        job_.abort();
        ++index_;

        double elapsedSec = (double)clock_.elapsed() / 1000.0;
        int doneCount = okCount_ + failedCount_;
        if (doneCount > 0 && elapsedSec > 0.5) {
            double avg = elapsedSec / (double)doneCount;
            avgSecPerFile_ = (avgSecPerFile_ <= 0.0) ? avg : (avgSecPerFile_ * 0.7 + avg * 0.3);
        }
        int left = paths_.size() - index_;
        remainText_ = (avgSecPerFile_ > 0.0 && left > 0) ? humanEta(avgSecPerFile_ * left)
                                                        : QString::fromUtf8("估算中");
        update();
    }

    if (running_ && !timer_->isActive()) timer_->start(5);
}

void AnalyzePage::finishAll(bool canceled) {
    if (!running_) return;
    running_ = false;
    doneVisible_ = true;
    canceledFlag_ = canceled;
    timer_->stop();
    job_.abort();
    MoodStore::instance().save();
    Log::info(QString::fromLatin1("AnalyzePage: finished ok=%1 failed=%2 canceled=%3")
                  .arg(okCount_).arg(failedCount_).arg(canceled ? 1 : 0));
    update();
    QTimer::singleShot(1100, this, SLOT(emitFinished()));
}

void AnalyzePage::emitFinished() {
    if (!doneVisible_) return;
    doneVisible_ = false;
    emit analysisFinished(okCount_, failedCount_, canceledFlag_);
}

void AnalyzePage::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), th.bg);

    int rad = Scale::px(th.cardRadiusBase) + 2;
    p.setPen(th.border);
    p.setBrush(th.panel);
    if (rad > 0) p.drawRoundedRect(cardRect_, rad, rad);
    else p.drawRect(cardRect_);

    int total = qMax(1, paths_.size());
    int done = qMin(index_, paths_.size());
    int percent = done * 100 / total;

    p.setFont(Scale::font(th.fontTitle, true));
    p.setPen(th.text);
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignLeft,
               QString::fromUtf8("生成分析数据"));
    p.setPen(th.accent);
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignRight,
               QString::fromLatin1("%1%").arg(percent));

    // Progress bar.
    p.setPen(Qt::NoPen);
    p.setBrush(th.panelPressed);
    if (rad > 0) p.drawRoundedRect(barRect_, barRect_.height() / 2, barRect_.height() / 2);
    else p.drawRect(barRect_);
    int w = barRect_.width() * done / total;
    if (w > 1) {
        QRect fill(barRect_.left(), barRect_.top(), w, barRect_.height());
        p.setBrush(th.accent);
        if (rad > 0) p.drawRoundedRect(fill, fill.height() / 2, fill.height() / 2);
        else p.drawRect(fill);
    }

    // One line per rect, plenty of vertical room between them.
    p.setFont(Scale::font(th.fontList, false));
    p.setPen(th.text);
    p.drawText(countRect_, Qt::AlignVCenter | Qt::AlignLeft,
               QString::fromLatin1("%1 / %2").arg(done).arg(paths_.size()));

    p.setPen(th.textDim);
    p.setFont(Scale::font(th.fontSub, false));
    p.drawText(nameRect_, Qt::AlignVCenter | Qt::AlignLeft, currentName_);

    QString stats;
    if (doneVisible_) {
        stats = QString::fromUtf8("完成 · 成功 %1 · 失败 %2").arg(okCount_).arg(failedCount_);
    } else {
        stats = QString::fromUtf8("成功 %1 · 失败 %2").arg(okCount_).arg(failedCount_);
        if (!remainText_.isEmpty()) stats += QString::fromUtf8(" · 剩余 ") + remainText_;
    }
    p.setFont(Scale::font(th.fontList, false));
    p.setPen(th.text);
    p.drawText(statsRect_, Qt::AlignVCenter | Qt::AlignLeft, stats);

    // Hint above the button, inside the card, on its own row.
    if (!doneVisible_) {
        p.setFont(Scale::font(th.fontSub, false));
        p.setPen(th.textDim);
        p.drawText(hintRect_, Qt::AlignCenter,
                   QString::fromUtf8("生成期间无法播放，取消后已完成的结果会保留"));
    }

    // Button: Cancel while running, Done afterwards.
    p.setPen(th.border);
    p.setBrush(pressedCancel_ ? th.panelPressed : (doneVisible_ ? th.accent : th.panelAlt));
    if (rad > 0) p.drawRoundedRect(cancelRect_, rad, rad);
    else p.drawRect(cancelRect_);
    p.setFont(Scale::font(th.fontList, true));
    p.setPen(doneVisible_ ? th.accentText : th.text);
    p.drawText(cancelRect_, Qt::AlignCenter,
               doneVisible_ ? QString::fromUtf8("完成") : QString::fromUtf8("取消生成"));
}

void AnalyzePage::mousePressEvent(QMouseEvent *e) {
    pressedCancel_ = cancelRect_.contains(e->pos());
    if (pressedCancel_) update();
}

void AnalyzePage::mouseReleaseEvent(QMouseEvent *e) {
    bool hit = pressedCancel_ && cancelRect_.contains(e->pos());
    pressedCancel_ = false;
    update();
    if (!hit) return;
    if (doneVisible_) {
        emitFinished();
    } else {
        cancelRequested_ = true;
    }
}

void AnalyzePage::resizeEvent(QResizeEvent *e) {
    Page::resizeEvent(e);
}

} // namespace cr
