#include "ui/pages/SearchPage.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "core/AppStrings.h"
#include <QSet>

namespace cr {

SearchPage::SearchPage(LibraryIndex *lib, QWidget *parent)
    : Page(parent),
      lib_(lib),
      edit_(new QLineEdit(this)),
      list_(new TouchList(this)),
      debounce_(new QTimer(this)) {
    debounce_->setSingleShot(true);
    debounce_->setInterval(200);
    connect(edit_, SIGNAL(textChanged(QString)), this, SLOT(onTextChanged(QString)));
    connect(debounce_, SIGNAL(timeout()), this, SLOT(runSearch()));
    connect(list_, SIGNAL(itemActivated(int)), this, SLOT(onItemActivated(int)));
    connect(list_, SIGNAL(itemLongPressed(int)), this, SLOT(onItemLongPressed(int)));
    list_->setEmptyText(trStr(Strings::SearchPlaceholder));
}

QString SearchPage::breadcrumb() const {
    return trStr(Strings::NavHome) + QString::fromUtf8(" > ") + trStr(Strings::NavSearch);
}

void SearchPage::onShown() {
    edit_->setFocus();
    relayout();
}

void SearchPage::onTextChanged(const QString &) {
    debounce_->start();
}

void SearchPage::runSearch() {
    rows_.clear();
    QVector<TouchListItem> listItems;
    if (!lib_) return;

    QString q = edit_->text().trimmed();
    if (q.isEmpty()) {
        list_->setEmptyText(trStr(Strings::SearchPlaceholder));
        list_->setItems(listItems);
        relayout();
        return;
    }

    SearchResults sr = lib_->search(q);
    QSet<QString> seenArtists;
    for (int i = 0; i < sr.byArtist.size(); ++i) {
        TrackInfo ti = lib_->trackAt(sr.byArtist[i]);
        QString art = ti.displayArtist();
        if (art.isEmpty() || seenArtists.contains(art)) continue;
        seenArtists.insert(art);
        HitRow hr; hr.kind = HitRow::HitArtist; hr.trackIndex = -1; hr.key = art;
        rows_.append(hr);
        TouchListItem it;
        it.title = art;
        it.subtitle = trStr(Strings::TabArtists);
        it.accent = true;
        listItems.append(it);
    }
    QSet<QString> seenAlbums;
    for (int i = 0; i < sr.byAlbum.size(); ++i) {
        TrackInfo ti = lib_->trackAt(sr.byAlbum[i]);
        QString ak = ti.albumKey;
        if (ak.isEmpty() || seenAlbums.contains(ak)) continue;
        seenAlbums.insert(ak);
        HitRow hr; hr.kind = HitRow::HitAlbum; hr.trackIndex = -1; hr.key = ak;
        rows_.append(hr);
        TouchListItem it;
        it.title = ti.displayAlbum();
        it.subtitle = trStr(Strings::TabAlbums);
        it.albumKey = ak;
        listItems.append(it);
    }
    QVector<int> combined = sr.byTitle + sr.byFileName;
    for (int i = 0; i < combined.size(); ++i) {
        TrackInfo ti = lib_->trackAt(combined[i]);
        HitRow hr; hr.kind = HitRow::HitTrack; hr.trackIndex = combined[i];
        rows_.append(hr);
        TouchListItem it;
        it.title = ti.displayTitle();
        it.subtitle = ti.displayArtist() + QString::fromUtf8(" \xc2\xb7 ") + ti.fileName;
        it.albumKey = ti.albumKey;
        it.hasRightAction = true;
        it.rightActionText.clear();   // TouchList draws the 3-dot icon
        listItems.append(it);
    }
    list_->setShowAlbumCover(true);
    list_->setEmptyText(trStr(Strings::NoResults));
    list_->setItems(listItems);
    relayout();
}

void SearchPage::relayout() {
    clearLintItems();
    Theme th = Theme::current();
    int margin = Scale::edgeMarginPx();
    int gap = Scale::minGapPx();
    int editH = Scale::minTouchPx();

    QRect editR(margin, margin, qMax(40, width() - 2 * margin), editH);
    edit_->setGeometry(editR);
    edit_->setFont(Scale::font(th.fontList, false));
    edit_->setStyleSheet(QString::fromLatin1(
        "QLineEdit { background: %1; color: %2; border: 1px solid %3; padding: 4px 8px; }")
        .arg(th.panelAlt.name(), th.text.name(), th.accent.name()));

    int listTop = editR.bottom() + gap + 1;
    list_->setGeometry(0, listTop, width(), qMax(40, height() - listTop));

    addHitTarget(QLatin1String("Search.Input"), editR, false);
    QVector<HitTarget> h;
    QVector<TextItem> t;
    list_->collectLintItems(h, t, QLatin1String("Search"));
    for (int i = 0; i < h.size(); ++i) addHitTarget(h[i].name, h[i].rect, h[i].allowEdge);
    for (int i = 0; i < t.size(); ++i) addTextItem(t[i].name, t[i].text, t[i].rect, t[i].fontPx, t[i].singleLine);
}

void SearchPage::onItemActivated(int index) {
    if (!lib_ || index < 0 || index >= rows_.size()) return;
    const HitRow &hr = rows_[index];
    if (hr.kind == HitRow::HitArtist) {
        emit openArtistRequested(hr.key);
    } else if (hr.kind == HitRow::HitAlbum) {
        emit openAlbumRequested(hr.key);
    } else if (hr.trackIndex >= 0 && hr.trackIndex < lib_->trackCount()) {
        QVector<TrackInfo> one;
        one.append(lib_->trackAt(hr.trackIndex));
        emit playTrackRequested(one, 0);
    }
}

void SearchPage::onItemLongPressed(int index) {
    if (!lib_ || index < 0 || index >= rows_.size()) return;
    if (rows_[index].kind == HitRow::HitTrack && rows_[index].trackIndex >= 0) {
        emit trackMenuRequested(lib_->trackAt(rows_[index].trackIndex));
    }
}

} // namespace cr
