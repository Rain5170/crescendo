#include "ui/widgets/Toast.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include <QPainter>

namespace cr {

Toast::Toast(QWidget *parent) : QWidget(parent), timer_(0) {
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    timer_ = new QTimer(this);
    timer_->setSingleShot(true);
    connect(timer_, SIGNAL(timeout()), this, SLOT(onTimeout()));
    hide();
}

void Toast::showMessage(const QString &msg, int durationMs) {
    message_ = msg;
    Theme th = Theme::current();
    QFont f = Scale::font(th.fontSub, false);
    QFontMetrics fm(f);
    int pw = parentWidget() ? parentWidget()->width() : Scale::width();
    int ph = parentWidget() ? parentWidget()->height() : Scale::height();
    int padX = Scale::px(16);
    int padY = Scale::px(10);
    int maxW = pw - 2 * Scale::edgeMarginPx();
    int w = qMin(maxW, fm.width(msg) + 2 * padX);
    int h = fm.height() + 2 * padY;
    setGeometry((pw - w) / 2, ph - Scale::px(120) - h, w, h);
    show();
    raise();
    update();
    timer_->start(durationMs);
}

void Toast::onTimeout() {
    hide();
}

void Toast::paintEvent(QPaintEvent *) {
    Theme th = Theme::current();
    QPainter p(this);
    p.fillRect(rect(), th.panelAlt);
    p.setPen(th.accent);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    p.setFont(Scale::font(th.fontSub, false));
    p.setPen(th.text);
    QRect tr = rect().adjusted(Scale::px(10), 0, -Scale::px(10), 0);
    QFontMetrics fm(p.font());
    p.drawText(tr, Qt::AlignCenter | Qt::TextSingleLine,
               fm.elidedText(message_, Qt::ElideRight, qMax(10, tr.width())));
}

} // namespace cr
