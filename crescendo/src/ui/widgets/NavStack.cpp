#include "ui/widgets/NavStack.h"
#include "core/Settings.h"
#include "audio/AudioEngine.h"
#include <QPainter>

namespace cr {

NavStack::NavStack(QWidget *parent)
    : QWidget(parent),
      animTimer_(0),
      animDurationMs_(240),
      animating_(false),
      animForward_(true),
      animTarget_(0) {
    animTimer_ = new QTimer(this);
    animTimer_->setInterval(25);
    connect(animTimer_, SIGNAL(timeout()), this, SLOT(onAnimTick()));
}

NavStack::~NavStack() {
    finishAnim();
    for (int i = 0; i < stack_.size(); ++i) {
        delete stack_[i];
    }
    stack_.clear();
}

void NavStack::setRoot(Page *rootPage) {
    finishAnim();
    for (int i = 0; i < stack_.size(); ++i) {
        delete stack_[i];
    }
    stack_.clear();
    if (!rootPage) return;
    rootPage->setParent(this);
    rootPage->setGeometry(rect());
    rootPage->show();
    rootPage->onShown();
    stack_.append(rootPage);
    emit currentChanged(rootPage);
}

void NavStack::push(Page *page, bool animate) {
    if (!page) return;
    finishAnim();
    Page *prev = currentPage();
    if (prev && prev->pageId() == page->pageId() && page->pageId() == QLatin1String("now_playing")) {
        delete page;
        return;
    }

    page->setParent(this);
    page->setGeometry(rect());
    stack_.append(page);

    // Spec section 1: the slide needs two full-window renders (grabWidget) and
    // that is the single heaviest thing the UI does. While the audio buffer is
    // running thin the page is simply shown instead - audio always wins.
    bool canAnimate = animate && !Settings::instance().performanceMode &&
                      width() > 0 && height() > 0 && !AudioEngine::audioStarved();
    if (canAnimate && prev) {
        startSlide(prev, page, true);
    } else {
        if (prev) prev->hide();
        page->show();
        page->raise();
        page->onShown();
    }
    emit currentChanged(page);
}

bool NavStack::pop(bool animate) {
    if (stack_.size() <= 1) return false;
    finishAnim();

    Page *top = stack_.last();
    stack_.remove(stack_.size() - 1);
    Page *dest = stack_.last();

    if (animate && !Settings::instance().performanceMode && width() > 0 && height() > 0 &&
        !AudioEngine::audioStarved()) {
        dest->setGeometry(rect());
        startSlide(top, dest, false);
        top->hide();
        delete top;
    } else {
        top->hide();
        delete top;
        dest->setGeometry(rect());
        dest->show();
        dest->onShown();
    }
    emit currentChanged(dest);
    return true;
}

void NavStack::popToHome(bool animate) {
    if (stack_.size() <= 1) return;
    finishAnim();

    Page *top = stack_.last();
    while (stack_.size() > 2) {
        Page *mid = stack_[stack_.size() - 2];
        stack_.remove(stack_.size() - 2);
        mid->hide();
        delete mid;
    }
    Q_UNUSED(animate);
    pop(animate);
    Q_UNUSED(top);
}

Page *NavStack::currentPage() const {
    return stack_.isEmpty() ? 0 : stack_.last();
}

int NavStack::depth() const {
    return stack_.size();
}

void NavStack::startSlide(Page *from, Page *to, bool forward) {
    from->setGeometry(rect());
    to->setGeometry(rect());
    from->show();
    to->show();
    snapFrom_ = QPixmap::grabWidget(from);
    snapTo_ = QPixmap::grabWidget(to);
    from->hide();
    to->hide();

    animTarget_ = to;
    animForward_ = forward;
    animating_ = true;
    animStart_.start();
    animTimer_->start();
    update();
}

void NavStack::onAnimTick() {
    if (!animating_) {
        animTimer_->stop();
        return;
    }
    if (animStart_.elapsed() >= animDurationMs_) {
        finishAnim();
        return;
    }
    update();
}

void NavStack::finishAnim() {
    if (!animating_) return;
    animTimer_->stop();
    animating_ = false;
    snapFrom_ = QPixmap();
    snapTo_ = QPixmap();
    Page *cur = currentPage();
    if (cur) {
        cur->setGeometry(rect());
        cur->show();
        cur->raise();
        cur->onShown();
    }
    animTarget_ = 0;
    update();
}

void NavStack::syncGeometry() {
    Page *cur = currentPage();
    if (cur && !animating_) {
        cur->setGeometry(rect());
    }
}

void NavStack::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    finishAnim();
    syncGeometry();
}

void NavStack::paintEvent(QPaintEvent *) {
    if (!animating_) return;
    float t = (float)animStart_.elapsed() / (float)animDurationMs_;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    // Cubic ease-out: 1 - (1 - t)^3
    float inv = 1.0f - t;
    float ease = 1.0f - inv * inv * inv;

    int w = width();
    int offset = qRound(ease * w);
    QPainter p(this);
    if (animForward_) {
        p.drawPixmap(-offset / 3, 0, snapFrom_);
        p.drawPixmap(w - offset, 0, snapTo_);
    } else {
        p.drawPixmap(-(w - offset) / 3, 0, snapTo_);
        p.drawPixmap(offset, 0, snapFrom_);
    }
}

} // namespace cr
