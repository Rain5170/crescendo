#include "ui/pages/BucketListPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"

namespace cr {

BucketListPage::BucketListPage(LibraryIndex *lib, Kind kind, QWidget *parent)
    : Page(parent), lib_(lib), kind_(kind), list_(new TouchList(this)) {
    connect(list_, SIGNAL(itemActivated(int)), this, SLOT(onItemActivated(int)));
    if (lib_) connect(lib_, SIGNAL(libraryChanged()), this, SLOT(refresh()));
    refresh();
}

QString BucketListPage::pageId() const {
    return (kind_ == KindGenres) ? QLatin1String("genres") : QLatin1String("years");
}

QString BucketListPage::breadcrumb() const {
    return trStr(Strings::NavLibrary) + QString::fromUtf8(" > ")
         + trStr(kind_ == KindGenres ? Strings::Genres : Strings::Years);
}

void BucketListPage::onShown() {
    refresh();
}

void BucketListPage::refresh() {
    if (!lib_) return;
    buckets_ = (kind_ == KindGenres) ? lib_->genres() : lib_->years();
    QVector<TouchListItem> rows;
    rows.reserve(buckets_.size());
    for (int i = 0; i < buckets_.size(); ++i) {
        TouchListItem it;
        it.title = buckets_[i].name;
        it.subtitle = QString::fromLatin1("%1 tracks").arg(buckets_[i].trackIndices.size());
        it.userData = i;
        rows.append(it);
    }
    list_->setEmptyText(trStr(Strings::NoResults));
    list_->setItems(rows);
    relayout();
}

void BucketListPage::onItemActivated(int index) {
    if (index < 0 || index >= buckets_.size()) return;
    if (kind_ == KindGenres) {
        emit genreSelected(buckets_[index].name);
    } else {
        emit yearSelected(buckets_[index].key.toInt());
    }
}

void BucketListPage::relayout() {
    clearLintItems();
    list_->setGeometry(0, 0, width(), height());
    QVector<HitTarget> h;
    QVector<TextItem> t;
    list_->collectLintItems(h, t, QLatin1String("Buckets"));
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
}

} // namespace cr
