#ifndef CRESCENDO_UI_THEME_H
#define CRESCENDO_UI_THEME_H

#include <QColor>
#include "core/Settings.h"

namespace cr {

struct Theme {
    Settings::ThemeStyle style;
    bool dark;

    QColor bg;
    QColor bgTop;
    QColor bgBottom;
    QColor panel;
    QColor panelAlt;
    QColor panelPressed;
    QColor border;
    QColor highlight;
    QColor accent;
    QColor accentText;
    QColor text;
    QColor textDim;
    QColor success;
    QColor warning;
    QColor danger;
    QColor disabled;

    int radiusBase;
    int cardRadiusBase;
    bool hasGradient;

    // Spacing tokens (base px before Scale::px)
    int spXs;
    int spSm;
    int spMd;
    int spLg;
    int spXl;

    // Typography tokens (base px before Scale::fontPx)
    int fontHero;
    int fontTitle;
    int fontList;
    int fontSub;
    int fontCaption;

    static Theme current();
    static Theme make(Settings::ThemeStyle style, bool dark);
};

} // namespace cr

#endif // CRESCENDO_UI_THEME_H
