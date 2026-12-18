#include "ui/Scale.h"
#include "core/Settings.h"
#include <QHash>

namespace cr {

static float g_scale = 1.0f;
static bool g_landscape = false;
static int g_width = 360;
static int g_height = 640;

void Scale::update(int width, int height) {
    if (width <= 0) width = 360;
    if (height <= 0) height = 640;
    g_width = width;
    g_height = height;
    g_landscape = (width >= height);
    float baseW = g_landscape ? 640.0f : 360.0f;
    float baseH = g_landscape ? 360.0f : 640.0f;
    float sx = (float)width / baseW;
    float sy = (float)height / baseH;
    g_scale = qMin(sx, sy);
    if (g_scale < 0.4f) g_scale = 0.4f;
    if (g_scale > 3.0f) g_scale = 3.0f;
}

float Scale::factor() { return g_scale; }
bool Scale::isLandscape() { return g_landscape; }
int Scale::width() { return g_width; }
int Scale::height() { return g_height; }

int Scale::px(int base) {
    if (base == 0) return 0;
    int v = qRound((float)base * g_scale);
    if (base > 0 && v < 1) v = 1;
    if (base < 0 && v > -1) v = -1;
    return v;
}

int Scale::minFontPx() {
    int v = qRound(16.0f * g_scale);
    return (v < 8) ? 8 : v;
}

int Scale::fontPx(int base) {
    float mult = (Settings::instance().fontScale == Settings::FontLarge) ? 1.15f : 1.0f;
    int v = qRound((float)base * g_scale * mult);
    int minF = minFontPx();
    return (v < minF) ? minF : v;
}

// Fonts are built constantly from paint code (every list row, every frame).
// Building and resolving a QFont is not free on S60, so identical requests are
// served from a tiny cache keyed by the resolved pixel size.
QFont Scale::font(int base, bool bold) {
    int px = fontPx(base);
    int key = (px << 1) | (bold ? 1 : 0);
    static QHash<int, QFont> cache;
    QHash<int, QFont>::const_iterator it = cache.constFind(key);
    if (it != cache.constEnd()) return it.value();

    QFont f;
#ifndef __SYMBIAN32__
    f.setFamily(QLatin1String("Microsoft YaHei"));
#endif
    f.setPixelSize(px);
    if (bold) f.setBold(true);
    cache.insert(key, f);
    return f;
}

int Scale::minTouchPx()  { return qMax(24, qRound(48.0f * g_scale)); }
int Scale::rowHeightPx() { return qMax(minTouchPx(), qRound(64.0f * g_scale)); }
int Scale::minGapPx()    { return qMax(3, qRound(8.0f * g_scale)); }
int Scale::edgeMarginPx(){ return qMax(3, qRound(8.0f * g_scale)); }

} // namespace cr
