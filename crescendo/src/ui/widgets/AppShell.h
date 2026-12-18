#ifndef CRESCENDO_UI_WIDGETS_APPSHELL_H
#define CRESCENDO_UI_WIDGETS_APPSHELL_H

#include <QPixmap>
#include <QTime>
#include <QTimer>
#include <QWidget>
#include "ui/widgets/NavStack.h"
#include "ui/widgets/TopBar.h"
#include "ui/widgets/MiniPlayer.h"
#include "ui/widgets/VolumeOverlay.h"
#include "ui/widgets/Toast.h"
#include "ui/widgets/ContextMenu.h"
#include "ui/widgets/ModalDialog.h"
#include "ui/widgets/PocketLock.h"
#include "ui/widgets/IdleOverlay.h"

namespace cr {

class AudioEngine;
class LibraryIndex;

class AppShell : public QWidget {
    Q_OBJECT
public:
    explicit AppShell(QWidget *parent = 0);
    ~AppShell();

    void setAudioContext(AudioEngine *engine, LibraryIndex *library);

    NavStack *navStack() const { return nav_; }
    TopBar *topBar() const { return topBar_; }
    MiniPlayer *miniPlayer() const { return mini_; }
    VolumeOverlay *volumeOverlay() const { return volOverlay_; }
    Toast *toast() const { return toast_; }
    ContextMenu *contextMenu() const { return ctxMenu_; }
    ModalDialog *modalDialog() const { return dialog_; }
    PocketLock *pocketLock() const { return pocketLock_; }
    IdleOverlay *idleOverlay() const { return idleOverlay_; }

    void showToast(const QString &msg, int ms = 2000);
    void raiseSystemOverlays();
    void navigateTo(Page *page, bool animate = true);
    void notifyUserActivity();
    void setIdleTimerEnabled(bool enabled);

public slots:
    void applyTheme();
    void applyOrientation();
    void navigateBack();
    void navigateHome();
    void showPocketLock();

public:
    void collectAllLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const;

signals:
    void requestOpenNowPlaying();
    void requestOpenSearch();
    void requestPlayPause();
    void requestExitApp();
    void requestBackgroundPlay();

protected:
    bool eventFilter(QObject *obj, QEvent *ev);
    void resizeEvent(QResizeEvent *e);
    void paintEvent(QPaintEvent *e);
    void keyPressEvent(QKeyEvent *e);

private slots:
    void onPageChanged(Page *p);
    void onVolumeChanged(int level, bool muted, bool showOverlay);
    void onDialogButton(int tag, int btnIdx);
    void onIdleTimeout();
    void onPocketUnlocked();

private:
    void layoutChildren();
    void ensureBackgroundCache();

    AudioEngine *engine_;
    LibraryIndex *library_;
    TopBar *topBar_;
    NavStack *nav_;
    MiniPlayer *mini_;
    ContextMenu *ctxMenu_;
    ModalDialog *dialog_;
    PocketLock *pocketLock_;
    IdleOverlay *idleOverlay_;
    VolumeOverlay *volOverlay_;
    Toast *toast_;

    QTimer *idleTimer_;
    bool idleTimerEnabled_;
    bool uiWindowActive_;
    QTime lastMoveActivity_;
    QPixmap bgCache_;
    quint32 bgStyleKey_;
    int fpsFrames_;
    QTime fpsClock_;
    int currentFps_;
};

} // namespace cr

#endif // CRESCENDO_UI_WIDGETS_APPSHELL_H
