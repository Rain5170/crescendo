#ifndef CRESCENDO_UI_PAGES_ANALYZEPAGE_H
#define CRESCENDO_UI_PAGES_ANALYZEPAGE_H

#include "analysis/MoodAnalyzer.h"
#include "ui/widgets/Page.h"
#include <QElapsedTimer>
#include <QStringList>
#include <QTimer>

namespace cr {

// Full-screen generation screen (spec section 6): while this runs the user
// cannot return to normal playback, playback is already paused by the caller,
// and the work is time-sliced so Cancel stays responsive.
class AnalyzePage : public Page {
    Q_OBJECT
public:
    explicit AnalyzePage(const QStringList &paths, QWidget *parent = 0);
    ~AnalyzePage();

    QString pageId() const { return QLatin1String("analyze"); }
    QString breadcrumb() const;
    bool showsMiniPlayer() const { return false; }

    void onShown();

signals:
    void analysisFinished(int okCount, int failedCount, bool canceled);

protected:
    bool eventFilter(QObject *obj, QEvent *ev);
    void paintEvent(QPaintEvent *e);
    void mousePressEvent(QMouseEvent *e);
    void mouseReleaseEvent(QMouseEvent *e);
    void resizeEvent(QResizeEvent *e);

private slots:
    void onTick();
    void emitFinished();

private:
    void relayout();
    void finishAll(bool canceled);

    QStringList paths_;
    int index_;
    int okCount_;
    int failedCount_;
    bool running_;
    bool cancelRequested_;
    bool pressedCancel_;
    bool doneVisible_;      // finished, summary shown, waiting to hand over
    bool canceledFlag_;
    MoodJob job_;
    QTimer *timer_;
    QString currentName_;
    QString remainText_;
    QRect cancelRect_;
    QRect barRect_;
    QRect titleRect_;
    QRect cardRect_;
    QRect countRect_;
    QRect nameRect_;
    QRect statsRect_;
    QRect hintRect_;
    QElapsedTimer clock_;
    double avgSecPerFile_;
};

} // namespace cr

#endif // CRESCENDO_UI_PAGES_ANALYZEPAGE_H
