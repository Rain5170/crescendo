#include "ui/widgets/Page.h"

namespace cr {

static bool g_lintEnabled = false;

void Page::setLintEnabled(bool on) { g_lintEnabled = on; }
bool Page::isLintEnabled() { return g_lintEnabled; }

Page::Page(QWidget *parent) : QWidget(parent) {
    setAttribute(Qt::WA_OpaquePaintEvent, false);
}

Page::~Page() {}

void Page::clearLintItems() {
    if (!hitTargets_.isEmpty()) hitTargets_.clear();
    if (!textItems_.isEmpty()) textItems_.clear();
}

void Page::addHitTarget(const QString &name, const QRect &rect, bool allowEdge) {
    if (!g_lintEnabled) return;
    hitTargets_.append(HitTarget(name, rect, allowEdge));
}

void Page::addTextItem(const QString &name, const QString &text, const QRect &rect, int fontPx, bool singleLine) {
    if (!g_lintEnabled) return;
    textItems_.append(TextItem(name, text, rect, fontPx, singleLine));
}

void Page::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    relayout();
}

} // namespace cr
