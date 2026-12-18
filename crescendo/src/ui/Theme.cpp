#include "ui/Theme.h"

namespace cr {

Theme Theme::current() {
    const Settings &st = Settings::instance();
    static Theme s_cached;
    static int s_style = -1;
    static int s_dark = -1;
    if (s_style != (int)st.theme || s_dark != (st.darkMode ? 1 : 0)) {
        s_cached = make(st.theme, st.darkMode);
        s_style = (int)st.theme;
        s_dark = st.darkMode ? 1 : 0;
    }
    return s_cached;
}

Theme Theme::make(Settings::ThemeStyle style, bool dark) {
    Theme t;
    t.style = style;
    t.dark = dark;

    t.spXs = 4;
    t.spSm = 8;
    t.spMd = 12;
    t.spLg = 16;
    t.spXl = 24;

    t.fontHero = 34;
    t.fontTitle = 27;
    t.fontList = 23;
    t.fontSub = 19;
    t.fontCaption = 17;

    if (style == Settings::Metro) {
        t.radiusBase = 0;
        t.cardRadiusBase = 2;
        t.hasGradient = false;
        if (dark) {
            t.bg           = QColor(0x0E, 0x10, 0x13);
            t.bgTop        = t.bg;
            t.bgBottom     = t.bg;
            t.panel        = QColor(0x1B, 0x1F, 0x26);
            t.panelAlt     = QColor(0x25, 0x2B, 0x35);
            t.panelPressed = QColor(0x00, 0x8C, 0xAA);
            t.border       = QColor(0x32, 0x39, 0x45);
            t.highlight    = QColor(0x2D, 0x34, 0x40);
            t.accent       = QColor(0x00, 0xB4, 0xD8);
            t.accentText   = QColor(0x07, 0x12, 0x18);
            t.text         = QColor(0xF6, 0xF8, 0xFA);
            t.textDim      = QColor(0xA6, 0xB0, 0xBC);
            t.success      = QColor(0x22, 0xC5, 0x5E);
            t.warning      = QColor(0xF5, 0x9E, 0x0B);
            t.danger       = QColor(0xEF, 0x44, 0x44);
            t.disabled     = QColor(0x5B, 0x62, 0x6E);
        } else {
            t.bg           = QColor(0xF3, 0xF5, 0xF8);
            t.bgTop        = t.bg;
            t.bgBottom     = t.bg;
            t.panel        = QColor(0xFF, 0xFF, 0xFF);
            t.panelAlt     = QColor(0xE6, 0xEA, 0xF0);
            t.panelPressed = QColor(0xB8, 0xEA, 0xF5);
            t.border       = QColor(0xCB, 0xD2, 0xDC);
            t.highlight    = QColor(0xDF, 0xE5, 0xED);
            t.accent       = QColor(0x00, 0x77, 0x9E);
            t.accentText   = QColor(0xFF, 0xFF, 0xFF);
            t.text         = QColor(0x11, 0x14, 0x18);
            t.textDim      = QColor(0x4A, 0x52, 0x5E);
            t.success      = QColor(0x15, 0x80, 0x3D);
            t.warning      = QColor(0xB4, 0x53, 0x09);
            t.danger       = QColor(0xB9, 0x1C, 0x1C);
            t.disabled     = QColor(0x9A, 0xA2, 0xAE);
        }
    } else {
        // Walkman industrial brushed-metal feel
        t.radiusBase = 8;
        t.cardRadiusBase = 12;
        t.hasGradient = true;
        if (dark) {
            t.bg           = QColor(0x12, 0x13, 0x16);
            t.bgTop        = QColor(0x25, 0x28, 0x2E);
            t.bgBottom     = QColor(0x0C, 0x0D, 0x10);
            t.panel        = QColor(0x1E, 0x20, 0x25);
            t.panelAlt     = QColor(0x2A, 0x2D, 0x34);
            t.panelPressed = QColor(0x3D, 0x28, 0x14);
            t.border       = QColor(0x3D, 0x42, 0x4D);
            t.highlight    = QColor(0x46, 0x4C, 0x58);
            t.accent       = QColor(0xFF, 0x7A, 0x00);
            t.accentText   = QColor(0x12, 0x0C, 0x06);
            t.text         = QColor(0xF5, 0xF5, 0xF7);
            t.textDim      = QColor(0xAE, 0xB3, 0xBE);
            t.success      = QColor(0x34, 0xD3, 0x99);
            t.warning      = QColor(0xFB, 0xBF, 0x24);
            t.danger       = QColor(0xF8, 0x71, 0x71);
            t.disabled     = QColor(0x5E, 0x63, 0x6D);
        } else {
            t.bg           = QColor(0xEA, 0xEC, 0xF0);
            t.bgTop        = QColor(0xF6, 0xF7, 0xFA);
            t.bgBottom     = QColor(0xDC, 0xE0, 0xE6);
            t.panel        = QColor(0xFA, 0xFB, 0xFC);
            t.panelAlt     = QColor(0xE2, 0xE5, 0xEB);
            t.panelPressed = QColor(0xFF, 0xE2, 0xC4);
            t.border       = QColor(0xC2, 0xC8, 0xD2);
            t.highlight    = QColor(0xFF, 0xFF, 0xFF);
            t.accent       = QColor(0xD9, 0x5B, 0x00);
            t.accentText   = QColor(0xFF, 0xFF, 0xFF);
            t.text         = QColor(0x16, 0x18, 0x1D);
            t.textDim      = QColor(0x4D, 0x52, 0x5C);
            t.success      = QColor(0x0F, 0x76, 0x6E);
            t.warning      = QColor(0xB4, 0x53, 0x09);
            t.danger       = QColor(0xB9, 0x1C, 0x1C);
            t.disabled     = QColor(0x96, 0x9C, 0xA6);
        }
    }
    return t;
}

} // namespace cr
