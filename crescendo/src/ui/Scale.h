#ifndef CRESCENDO_UI_SCALE_H
#define CRESCENDO_UI_SCALE_H

#include <QFont>

namespace cr {

class Scale {
public:
    static void update(int width, int height);
    static float factor();
    static bool isLandscape();
    static int width();
    static int height();

    static int px(int base);
    static int fontPx(int base);
    static QFont font(int base, bool bold = false);

    // Spec section 6 redlines
    static int minFontPx();
    static int minTouchPx();
    static int rowHeightPx();
    static int minGapPx();
    static int edgeMarginPx();
};

} // namespace cr

#endif // CRESCENDO_UI_SCALE_H
