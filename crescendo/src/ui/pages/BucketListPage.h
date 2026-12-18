#ifndef CRESCENDO_UI_PAGES_BUCKETLISTPAGE_H
#define CRESCENDO_UI_PAGES_BUCKETLISTPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/TouchList.h"
#include "library/LibraryIndex.h"

namespace cr {

class BucketListPage : public Page {
    Q_OBJECT
public:
    enum Kind {
        KindGenres = 0,
        KindYears
    };

    BucketListPage(LibraryIndex *lib, Kind kind, QWidget *parent = 0);

    QString pageId() const;
    QString breadcrumb() const;
    void relayout();
    void onShown();

signals:
    void genreSelected(const QString &genre);
    void yearSelected(int year);

private slots:
    void onItemActivated(int index);
    void refresh();

private:
    LibraryIndex *lib_;
    Kind kind_;
    TouchList *list_;
    QVector<CategoryGroup> buckets_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_BUCKETLISTPAGE_H
