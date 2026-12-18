#ifndef CRESCENDO_UI_PAGES_SEARCHPAGE_H
#define CRESCENDO_UI_PAGES_SEARCHPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/TouchList.h"
#include "library/LibraryIndex.h"
#include <QLineEdit>
#include <QTimer>

namespace cr {

class SearchPage : public Page {
    Q_OBJECT
public:
    explicit SearchPage(LibraryIndex *lib, QWidget *parent = 0);

    QString pageId() const { return QLatin1String("search"); }
    QString breadcrumb() const;
    void relayout();
    void onShown();

    QLineEdit *lineEdit() const { return edit_; }

signals:
    void playTrackRequested(const QVector<TrackInfo> &tracks, int startIndex);
    void trackMenuRequested(const TrackInfo &track);
    void openAlbumRequested(const QString &albumKey);
    void openArtistRequested(const QString &artistName);

private slots:
    void onTextChanged(const QString &txt);
    void runSearch();
    void onItemActivated(int index);
    void onItemLongPressed(int index);

private:
    struct HitRow {
        enum Kind { HitTrack = 0, HitAlbum, HitArtist };
        Kind kind;
        int trackIndex;
        QString key;
    };

    LibraryIndex *lib_;
    QLineEdit *edit_;
    TouchList *list_;
    QTimer *debounce_;
    QVector<HitRow> rows_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_SEARCHPAGE_H
