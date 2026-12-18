#include "ui/widgets/ScrollBox.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/widgets/Slider.h"
#include "ui/widgets/Switch.h"
#include "ui/widgets/Chips.h"
#include "ui/widgets/TabStrip.h"
#include <QChildEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

namespace cr {

ScrollBox::ScrollBox(QWidget *parent)
    : QWidget(parent),
      content_(new QWidget(this)),
      contentH_(100),
      scrollY_(0),
      tracking_(false),
      dragging_(false),
      pressY_(0),
      startScroll_(0),
      pressTarget_(0) {
    content_->installEventFilter(this);
}

void ScrollBox::setContentHeight(int h) {
    contentH_ = qMax(height(), h);
    clampScroll();
    content_->setGeometry(0, -scrollY_, width(), contentH_);
    installFiltersOnChildren();
    update();
}

void ScrollBox::setScrollY(int y) {
    scrollY_ = y;
    clampScroll();
    content_->setGeometry(0, -scrollY_, width(), contentH_);
    update();
}

void ScrollBox::clampScroll() {
    int mx = qMax(0, contentH_ - height());
    if (scrollY_ < 0) scrollY_ = 0;
    if (scrollY_ > mx) scrollY_ = mx;
}

void ScrollBox::installFiltersOnChildren() {
    QObjectList ch = content_->children();
    for (int i = 0; i < ch.size(); ++i) {
        QWidget *w = qobject_cast<QWidget*>(ch[i]);
        if (w) w->installEventFilter(this);
    }
}

void ScrollBox::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    if (contentH_ < height()) contentH_ = height();
    clampScroll();
    content_->setGeometry(0, -scrollY_, width(), contentH_);
}

void ScrollBox::wheelEvent(QWheelEvent *e) {
    setScrollY(scrollY_ - e->delta() / 2);
    e->accept();
}

void ScrollBox::paintEvent(QPaintEvent *) {
    int mx = qMax(0, contentH_ - height());
    if (mx > 0 && height() > 40) {
        Theme th = Theme::current();
        QPainter p(this);
        int bw = qMax(3, Scale::px(4));
        int thH = qMax(Scale::px(24), height() * height() / contentH_);
        int ty = (height() - thH) * scrollY_ / mx;
        p.fillRect(QRect(width() - bw - 1, ty, bw, thH), th.accent);
    }
}

bool ScrollBox::eventFilter(QObject *obj, QEvent *ev) {
    QWidget *w = qobject_cast<QWidget*>(obj);
    if (!w) return false;
    if (ev->type() == QEvent::ChildAdded) {
        installFiltersOnChildren();
        return false;
    }

    // Do not hijack horizontal Slider drags once Slider begins dragging,
    // unless a clear vertical gesture happened first.
    if (ev->type() == QEvent::MouseButtonPress) {
        QMouseEvent *me = static_cast<QMouseEvent*>(ev);
        tracking_ = true;
        dragging_ = false;
        pressY_ = me->globalY();
        startScroll_ = scrollY_;
        pressTarget_ = w;
        return false;
    }
    if (ev->type() == QEvent::MouseMove && tracking_) {
        QMouseEvent *me = static_cast<QMouseEvent*>(ev);
        int dy = me->globalY() - pressY_;
        int thresh = qMax(8, Scale::px(12));
        if (!dragging_ && qAbs(dy) > thresh) {
            if (qobject_cast<Slider*>(pressTarget_)) {
                // Keep horizontal sliders responsive if user didn't drag strongly vertically
                if (qAbs(dy) < thresh * 2) return false;
            }
            dragging_ = true;
            // Cancel hover/press state on child cleanly by ignoring further child moves
        }
        if (dragging_) {
            setScrollY(startScroll_ - dy);
            return true;
        }
    }
    if (ev->type() == QEvent::MouseButtonRelease && tracking_) {
        tracking_ = false;
        if (dragging_) {
            dragging_ = false;
            pressTarget_ = 0;
            return true;
        }
        pressTarget_ = 0;
    }
    return false;
}

void ScrollBox::registerLintTarget(QWidget *w, const QString &name) {
    Entry e; e.w = w; e.name = name;
    entries_.append(e);
}

void ScrollBox::clearLintTargets() {
    entries_.clear();
}

void ScrollBox::collectLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (!Page::isLintEnabled() || !isVisible()) return;
    QPoint boxOff = pos();
    for (int i = 0; i < entries_.size(); ++i) {
        QWidget *w = entries_[i].w;
        if (!w || !w->isVisible()) continue;
        QRect mapped(w->mapTo(const_cast<ScrollBox*>(this), QPoint(0, 0)), w->size());
        if (mapped.top() < 0 || mapped.bottom() > height() - 1) continue;

        if (Switch *sw = qobject_cast<Switch*>(w)) {
            QVector<HitTarget> h; QVector<TextItem> t;
            sw->collectLintItems(h, t, entries_[i].name);
            QPoint d = boxOff + content_->pos();
            for (int k = 0; k < h.size(); ++k) { h[k].rect.translate(d); hits.append(h[k]); }
            for (int k = 0; k < t.size(); ++k) { t[k].rect.translate(d); texts.append(t[k]); }
        } else if (Slider *sl = qobject_cast<Slider*>(w)) {
            QVector<HitTarget> h; QVector<TextItem> t;
            sl->collectLintItems(h, t, entries_[i].name);
            QPoint d = boxOff + content_->pos();
            for (int k = 0; k < h.size(); ++k) { h[k].rect.translate(d); hits.append(h[k]); }
            for (int k = 0; k < t.size(); ++k) { t[k].rect.translate(d); texts.append(t[k]); }
        } else if (Chips *ch = qobject_cast<Chips*>(w)) {
            QVector<HitTarget> h; QVector<TextItem> t;
            ch->collectLintItems(h, t, entries_[i].name);
            QPoint d = boxOff + content_->pos();
            for (int k = 0; k < h.size(); ++k) { h[k].rect.translate(d); hits.append(h[k]); }
            for (int k = 0; k < t.size(); ++k) { t[k].rect.translate(d); texts.append(t[k]); }
        } else if (TabStrip *tb = qobject_cast<TabStrip*>(w)) {
            QVector<HitTarget> h; QVector<TextItem> t;
            tb->collectLintItems(h, t, entries_[i].name);
            QPoint d = boxOff + content_->pos();
            for (int k = 0; k < h.size(); ++k) { h[k].rect.translate(d); hits.append(h[k]); }
            for (int k = 0; k < t.size(); ++k) { t[k].rect.translate(d); texts.append(t[k]); }
        } else {
            hits.append(HitTarget(entries_[i].name, mapped.translated(boxOff), false));
        }
    }
}

} // namespace cr
