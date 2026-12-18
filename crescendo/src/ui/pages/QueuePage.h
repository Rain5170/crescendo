#ifndef CRESCENDO_UI_PAGES_QUEUEPAGE_H
#define CRESCENDO_UI_PAGES_QUEUEPAGE_H

#include "ui/widgets/Page.h"
#include "ui/widgets/TouchList.h"
#include "audio/AudioEngine.h"

namespace cr {

class QueuePage : public Page {
    Q_OBJECT
public:
    explicit QueuePage(AudioEngine *engine, QWidget *parent = 0);

    QString pageId() const { return QLatin1String("queue"); }
    QString breadcrumb() const;
    void relayout();
    void onShown();

protected:
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);

private slots:
    void onTrackChanged(int index);
    void refreshQueue();
    void onItemActivated(int index);
    void onRightAction(int index);
    void onMoveRequested(int fromIdx, int toIdx);

private:
    AudioEngine *engine_;
    TouchList *list_;
    bool reorder_;
    QRect btnMode_;
    QRect btnReorder_;
    QRect btnClear_;
    int pressedBtn_;
    bool dirtyWhileHidden_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_QUEUEPAGE_H
