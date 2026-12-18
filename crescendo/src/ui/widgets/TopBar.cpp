#include "ui/widgets/TopBar.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/Icons.h"
#include "platform/Vibra.h"
#include <QMouseEvent>
#include <QPainter>
#include <QTime>

namespace cr {

TopBar::TopBar(QWidget *parent)
    : QWidget(parent),
      canGoBack_(false),
      pressedBtn_(0),
      clockTimer_(0),
      holdTimer_(0),
      holdFired_(false) {
    clockText_ = QTime::currentTime().toString(QLatin1String("HH:mm"));
    clockTimer_ = new QTimer(this);
    clockTimer_->setInterval(15000);
    connect(clockTimer_, SIGNAL(timeout()), this, SLOT(onClockTick()));
    clockTimer_->start();

    holdTimer_ = new QTimer(this);
    holdTimer_->setSingleShot(true);
    holdTimer_->setInterval(600);
    connect(holdTimer_, SIGNAL(timeout()), this, SLOT(onBackHold()));
}

void TopBar::setClockActive(bool on) {
    if (!clockTimer_) return;
    if (on && isVisible()) {
        onClockTick();
        if (!clockTimer_->isActive()) clockTimer_->start();
    } else if (clockTimer_->isActive()) {
        clockTimer_->stop();
    }
}

void TopBar::showEvent(QShowEvent *e) {
    QWidget::showEvent(e);
    setClockActive(true);
}

void TopBar::hideEvent(QHideEvent *e) {
    if (clockTimer_ && clockTimer_->isActive()) clockTimer_->stop();
    QWidget::hideEvent(e);
}

void TopBar::setBreadcrumb(const QString &text) {
    if (breadcrumb_ != text) {
        breadcrumb_ = text;
        update();
    }
}

void TopBar::setCanGoBack(bool canBack) {
    if (canGoBack_ != canBack) {
        canGoBack_ = canBack;
        updateRects();
        update();
    }
}

int TopBar::preferredHeight() const {
    return qMax(Scale::minTouchPx() + Scale::px(8), Scale::px(56));
}

void TopBar::onClockTick() {
    QString now = QTime::currentTime().toString(QLatin1String("HH:mm"));
    if (now != clockText_) {
        clockText_ = now;
        update();
    }
}

void TopBar::onBackHold() {
    if (pressedBtn_ == 1 && canGoBack_) {
        holdFired_ = true;
        Vibra::instance().pulse(Vibra::LongPress);
        emit homeLongPressed();
    }
}

void TopBar::updateRects() {
    int m = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int btnSz = qMax(Scale::minTouchPx(), height() - m);
    if (btnSz > height() - 4) btnSz = height() - 4;
    int y = (height() - btnSz) / 2;

    if (canGoBack_) {
        backRect_ = QRect(m, y, btnSz, btnSz);
    } else {
        backRect_ = QRect();
    }

    searchRect_ = QRect(width() - m - btnSz, y, btnSz, btnSz);
    int clockW = Scale::px(58);
    clockRect_ = QRect(searchRect_.left() - gap - clockW, 0, clockW, height());

    int left = canGoBack_ ? (backRect_.right() + gap) : (m + Scale::px(4));
    int right = clockRect_.left() - gap;
    titleRect_ = QRect(left, 0, qMax(10, right - left), height());
}

void TopBar::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    updateRects();
}

void TopBar::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);

    p.fillRect(rect(), th.panel);
    p.setPen(th.border);
    p.drawLine(0, height() - 1, width(), height() - 1);

    int icoSz = Scale::px(24);
    if (canGoBack_) {
        if (pressedBtn_ == 1) {
            p.fillRect(backRect_, th.panelPressed);
        }
        QRect ir(backRect_.center().x() - icoSz / 2, backRect_.center().y() - icoSz / 2, icoSz, icoSz);
        Icons::draw(&p, Icons::Back, ir, th.text);
    }

    if (pressedBtn_ == 2) {
        p.fillRect(searchRect_, th.panelPressed);
    }
    QRect sr(searchRect_.center().x() - icoSz / 2, searchRect_.center().y() - icoSz / 2, icoSz, icoSz);
    Icons::draw(&p, Icons::Search, sr, th.text);

    QFont tf = Scale::font(th.fontTitle, true);
    p.setFont(tf);
    p.setPen(th.text);
    QFontMetrics fm(tf);
    QString elided = fm.elidedText(breadcrumb_, Qt::ElideLeft, titleRect_.width());
    p.drawText(titleRect_, Qt::AlignVCenter | Qt::AlignLeft, elided);

    QFont cf = Scale::font(th.fontCaption, false);
    p.setFont(cf);
    p.setPen(th.textDim);
    p.drawText(clockRect_, Qt::AlignVCenter | Qt::AlignRight, clockText_);
}

void TopBar::mousePressEvent(QMouseEvent *e) {
    holdFired_ = false;
    if (canGoBack_ && backRect_.contains(e->pos())) {
        pressedBtn_ = 1;
        holdTimer_->start();
        update();
    } else if (searchRect_.contains(e->pos())) {
        pressedBtn_ = 2;
        update();
    } else {
        pressedBtn_ = 0;
    }
}

void TopBar::mouseReleaseEvent(QMouseEvent *e) {
    holdTimer_->stop();
    int prev = pressedBtn_;
    pressedBtn_ = 0;
    update();
    if (holdFired_) return;
    if (prev == 1 && canGoBack_ && backRect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit backClicked();
    } else if (prev == 2 && searchRect_.contains(e->pos())) {
        Vibra::instance().pulse(Vibra::Tap);
        emit searchClicked();
    }
}

void TopBar::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    Theme th = Theme::current();
    if (canGoBack_) {
        hits.append(HitTarget(QLatin1String("TopBar.Back"), backRect_.translated(pos()), false));
    }
    hits.append(HitTarget(QLatin1String("TopBar.Search"), searchRect_.translated(pos()), false));
    texts.append(TextItem(QLatin1String("TopBar.Breadcrumb"), breadcrumb_,
                          titleRect_.translated(pos()), Scale::fontPx(th.fontTitle), true));
    texts.append(TextItem(QLatin1String("TopBar.Clock"), clockText_,
                          clockRect_.translated(pos()), Scale::fontPx(th.fontCaption), true));
}

} // namespace cr
