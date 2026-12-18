#ifndef CRESCENDO_UI_ICONS_H
#define CRESCENDO_UI_ICONS_H

#include <QColor>
#include <QPixmap>

class QPainter;
class QRect;

namespace cr {

class Icons {
public:
    enum Id {
        Play = 0,
        Pause,
        Next,
        Prev,
        FastForward,
        Rewind,
        Sequential,
        RepeatAll,
        RepeatOne,
        Shuffle,
        Eq,
        Favorite,
        FavoriteFilled,
        Search,
        Settings,
        Back,
        Home,
        Library,
        Folder,
        Album,
        Artist,
        Playlist,
        MusicNote,
        Queue,
        Volume,
        VolumeMute,
        Lock,
        Unlock,
        ThemeIcon,
        Rotate,
        CoverFlow,
        Check,
        Plus,
        Trash,
        Info,
        More,
        Dre,
        Spatial,
        Calibration,
        Sleep,
        MoreVertical,
        Close,
        ArrowUp,
        ArrowDown,
        Reorder
    };

    static QPixmap pixmap(Id id, int sizePx, const QColor &color);
    static void draw(QPainter *p, Id id, const QRect &rect, const QColor &color);
};

} // namespace cr

#endif // CRESCENDO_UI_ICONS_H
