#ifndef CRESCENDO_UI_PAGES_HOMEPAGE_H
#define CRESCENDO_UI_PAGES_HOMEPAGE_H

#include "ui/widgets/Page.h"
#include "ui/Icons.h"
#include <QVector>

namespace cr {

class HomePage : public Page {
    Q_OBJECT
public:
    enum EntryId {
        EntryLibrary = 0,
        EntryNowPlaying,
        EntrySearch,
        EntrySettings,
        EntryCoverFlow,
        EntryMoodMap,
        EntryAnalyze
    };

    explicit HomePage(QWidget *parent = 0);

    QString pageId() const { return QLatin1String("home"); }
    QString breadcrumb() const;
    bool isHomePage() const { return true; }
    void relayout();

signals:
    void entryActivated(int entryId);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private:
    struct Item {
        EntryId id;
        QString title;
        QString sub;
        Icons::Id icon;
        QRect rect;
        bool accent;
    };

    void rebuildItems();

    QVector<Item> items_;
    int pressedIdx_;
};

class StubPage : public Page {
    Q_OBJECT
public:
    StubPage(const QString &id, const QString &crumb, const QString &desc, QWidget *parent = 0);

    QString pageId() const { return id_; }
    QString breadcrumb() const { return crumb_; }
    void relayout();

protected:
    void paintEvent(QPaintEvent *e);

private:
    QString id_;
    QString crumb_;
    QString desc_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_HOMEPAGE_H
