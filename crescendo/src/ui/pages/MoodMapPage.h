#ifndef CRESCENDO_UI_PAGES_MOODMAPPAGE_H
#define CRESCENDO_UI_PAGES_MOODMAPPAGE_H

#include "ui/widgets/Page.h"
#include <QPixmap>
#include <QRect>
#include <QStringList>
#include <QVector>

class QPainter;

namespace cr {

class LibraryIndex;

// "Mood - tempo" plane (spec section 8). Horizontal axis is valence (mood)
// low -> high, vertical axis is arousal (tempo) bottom -> top.
//
// Portrait: title / legend row / map / info card / hint (stacked).
// Landscape: title, then map on the LEFT and a side panel on the RIGHT that
// holds the legend, the selected point summary and the action button. This
// keeps the map square-ish instead of squeezing it into a thin strip.
class MoodMapPage : public Page {
    Q_OBJECT
public:
    explicit MoodMapPage(LibraryIndex *lib, QWidget *parent = 0);

    QString pageId() const { return QLatin1String("moodmap"); }
    QString breadcrumb() const;
    void onShown();
    void relayout();

signals:
    void requestAnalyze();
    // One tap selects a cluster; a second tap (or tapping the info card)
    // queues EVERY track in that cluster and starts a shuffled session.
    void playClusterRequested(const QStringList &paths);

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private:
    struct Cluster {
        QPoint px;
        int count;
        int channel;
        QVector<int> pointIndices;
    };

    void rebuildBackground();
    void rebuildClusters();
    void drawLegend(QPainter &p, const QRect &area) const;
    void drawInfo(QPainter &p, const QRect &area) const;
    int infoCardHeight(int w) const;
    int clusterAt(const QPoint &p) const;
    QStringList clusterPaths(int idx) const;
    void triggerPlay(int idx);

    LibraryIndex *lib_;
    QPixmap bg_;
    bool landscape_;
    QRect mapRect_;
    QRect sideRect_;
    QRect titleRect_;
    QRect legendRect_;
    QRect infoRect_;
    QRect actionRect_;
    QVector<Cluster> clusters_;
    int selected_;
    int analyzedCount_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_MOODMAPPAGE_H
