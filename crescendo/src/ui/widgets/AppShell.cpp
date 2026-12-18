#include "ui/widgets/AppShell.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "audio/AudioEngine.h"
#include "library/LibraryIndex.h"
#include "core/Settings.h"
#include "core/AppStrings.h"
#include "platform/Orientation.h"
#include "platform/VolumeController.h"
#include <QApplication>
#include <QKeyEvent>
#include <QPainter>

namespace cr {

static const int kDialogTagExit = 9001;

AppShell::AppShell(QWidget *parent)
    : QWidget(parent),
      engine_(0),
      library_(0),
      topBar_(0),
      nav_(0),
      mini_(0),
      ctxMenu_(0),
      dialog_(0),
      pocketLock_(0),
      idleOverlay_(0),
      volOverlay_(0),
      toast_(0),
      idleTimer_(new QTimer(this)),
      idleTimerEnabled_(true),
      uiWindowActive_(true),
      bgStyleKey_(0),
      fpsFrames_(0),
      currentFps_(0) {
    Scale::update(width() > 0 ? width() : 360, height() > 0 ? height() : 640);

    topBar_ = new TopBar(this);
    nav_ = new NavStack(this);
    mini_ = new MiniPlayer(this);
    ctxMenu_ = new ContextMenu(this);
    dialog_ = new ModalDialog(this);
    pocketLock_ = new PocketLock(this);
    idleOverlay_ = new IdleOverlay(this);
    volOverlay_ = new VolumeOverlay(this);
    toast_ = new Toast(this);

    connect(topBar_, SIGNAL(backClicked()), this, SLOT(navigateBack()));
    connect(topBar_, SIGNAL(homeLongPressed()), this, SLOT(navigateHome()));
    connect(topBar_, SIGNAL(searchClicked()), this, SIGNAL(requestOpenSearch()));

    connect(mini_, SIGNAL(playPauseClicked()), this, SIGNAL(requestPlayPause()));
    connect(mini_, SIGNAL(openNowPlayingClicked()), this, SIGNAL(requestOpenNowPlaying()));

    connect(nav_, SIGNAL(currentChanged(Page*)), this, SLOT(onPageChanged(Page*)));
    connect(&VolumeController::instance(), SIGNAL(volumeChanged(int,bool,bool)),
            this, SLOT(onVolumeChanged(int,bool,bool)));
    connect(dialog_, SIGNAL(buttonClicked(int,int)), this, SLOT(onDialogButton(int,int)));
    connect(pocketLock_, SIGNAL(unlocked()), this, SLOT(onPocketUnlocked()));

    idleTimer_->setSingleShot(true);
    idleTimer_->setInterval(10000);
    connect(idleTimer_, SIGNAL(timeout()), this, SLOT(onIdleTimeout()));

    fpsClock_.start();
    qApp->installEventFilter(this);
    if (idleTimerEnabled_ && Settings::instance().idleAnimation) idleTimer_->start();
}

AppShell::~AppShell() {
    if (qApp) qApp->removeEventFilter(this);
}

void AppShell::setAudioContext(AudioEngine *engine, LibraryIndex *library) {
    engine_ = engine;
    library_ = library;
}

void AppShell::raiseSystemOverlays() {
    if (toast_) toast_->raise();
    if (volOverlay_) volOverlay_->raise();
}

void AppShell::notifyUserActivity() {
    if (idleOverlay_ && idleOverlay_->isVisible()) idleOverlay_->nudge();
    if (uiWindowActive_ && !isMinimized() && idleTimerEnabled_ && Settings::instance().idleAnimation) {
        idleTimer_->start(10000);
    } else {
        idleTimer_->stop();
    }
}

void AppShell::setIdleTimerEnabled(bool enabled) {
    idleTimerEnabled_ = enabled;
    if (!enabled) {
        idleTimer_->stop();
        idleOverlay_->stopIdle();
    } else {
        notifyUserActivity();
    }
}

bool AppShell::eventFilter(QObject *obj, QEvent *ev) {
    QEvent::Type t = ev->type();
    if (t == QEvent::MouseButtonPress) {
        notifyUserActivity();
    } else if (t == QEvent::MouseMove) {
        if (!lastMoveActivity_.isValid() || lastMoveActivity_.elapsed() >= 1000) {
            lastMoveActivity_.start();
            notifyUserActivity();
        }
    } else if (t == QEvent::KeyPress) {
        QKeyEvent *ke = static_cast<QKeyEvent*>(ev);
        if (ke->key() != Qt::Key_VolumeUp && ke->key() != Qt::Key_VolumeDown && ke->key() != Qt::Key_VolumeMute) {
            notifyUserActivity();
        }
    } else if (t == QEvent::ApplicationDeactivate || t == QEvent::WindowDeactivate) {
        if (uiWindowActive_) {
            uiWindowActive_ = false;
            idleTimer_->stop();
            if (idleOverlay_) idleOverlay_->stopIdle();
            if (topBar_) topBar_->setClockActive(false);
            if (engine_) {
                engine_->setUiActive(false);
                engine_->saveSessionNow();
            }
            if (library_) library_->flushPendingStats();
            Settings::instance().flushPendingSave();
        }
    } else if (t == QEvent::ApplicationActivate || t == QEvent::WindowActivate) {
        if (!isMinimized() && !uiWindowActive_) {
            uiWindowActive_ = true;
            if (topBar_) topBar_->setClockActive(true);
            if (engine_ && (!pocketLock_ || !pocketLock_->isVisible())) {
                engine_->setUiActive(true);
            }
            notifyUserActivity();
        }
    } else if (t == QEvent::WindowStateChange && obj == this) {
        if (isMinimized()) {
            uiWindowActive_ = false;
            idleTimer_->stop();
            if (idleOverlay_) idleOverlay_->stopIdle();
            if (topBar_) topBar_->setClockActive(false);
            if (engine_) {
                engine_->setUiActive(false);
                engine_->saveSessionNow();
            }
            if (library_) library_->flushPendingStats();
            Settings::instance().flushPendingSave();
        } else if (!uiWindowActive_) {
            uiWindowActive_ = true;
            if (topBar_) topBar_->setClockActive(true);
            if (engine_ && (!pocketLock_ || !pocketLock_->isVisible())) {
                engine_->setUiActive(true);
            }
            notifyUserActivity();
        }
    }
    return false;
}

void AppShell::onIdleTimeout() {
    if (!uiWindowActive_ || isMinimized()) return;
    if (!idleTimerEnabled_ || !Settings::instance().idleAnimation) return;
    if (pocketLock_->isVisible() || dialog_->isVisible() || ctxMenu_->isVisible()) return;
    idleOverlay_->startIdle();
    raiseSystemOverlays();
}

void AppShell::onPocketUnlocked() {
    if (engine_ && uiWindowActive_ && !isMinimized()) {
        engine_->setUiActive(true);
    }
    notifyUserActivity();
}

void AppShell::showToast(const QString &msg, int ms) {
    toast_->showMessage(msg, ms);
    raiseSystemOverlays();
}

void AppShell::applyTheme() {
    Page *cur = nav_->currentPage();
    if (cur) cur->onThemeChanged();
    topBar_->update();
    mini_->update();
    ctxMenu_->update();
    dialog_->update();
    pocketLock_->update();
    idleOverlay_->update();
    volOverlay_->update();
    toast_->update();
    update();
    notifyUserActivity();
}

void AppShell::applyOrientation() {
    Orientation::apply(this, Settings::instance().orientMode);
}

void AppShell::navigateTo(Page *page, bool animate) {
    nav_->push(page, animate);
}

void AppShell::navigateBack() {
    if (pocketLock_->isVisible()) return;
    if (idleOverlay_->isVisible()) {
        idleOverlay_->stopIdle();
        notifyUserActivity();
        return;
    }
    if (ctxMenu_->isVisible()) {
        ctxMenu_->closeMenu();
        return;
    }
    if (dialog_->isVisible()) {
        dialog_->dismiss();
        return;
    }
    if (!nav_->pop(true)) {
        QStringList btns;
        btns << trStr(Strings::BackgroundPlay) << trStr(Strings::ExitApp) << trStr(Strings::Cancel);
        dialog_->showChoices(kDialogTagExit, trStr(Strings::ConfirmExitTitle),
                             trStr(Strings::AppName), btns);
        raiseSystemOverlays();
    }
}

void AppShell::navigateHome() {
    if (pocketLock_->isVisible()) return;
    idleOverlay_->stopIdle();
    ctxMenu_->closeMenu();
    dialog_->dismiss();
    nav_->popToHome(true);
}

void AppShell::showPocketLock() {
    idleOverlay_->stopIdle();
    ctxMenu_->closeMenu();
    dialog_->dismiss();
    if (engine_) engine_->setUiActive(false);
    pocketLock_->lock();
    raiseSystemOverlays();
}

void AppShell::onDialogButton(int tag, int btnIdx) {
    if (tag == kDialogTagExit) {
        if (btnIdx == 0) {
            emit requestBackgroundPlay();
        } else if (btnIdx == 1) {
            emit requestExitApp();
        }
    }
}

void AppShell::onPageChanged(Page *p) {
    if (!p) return;
    topBar_->setBreadcrumb(p->breadcrumb());
    topBar_->setCanGoBack(nav_->depth() > 1);
    layoutChildren();
}

void AppShell::onVolumeChanged(int level, bool muted, bool showOverlay) {
    if (showOverlay) {
        volOverlay_->showVolume(level, muted);
        raiseSystemOverlays();
    }
}

void AppShell::layoutChildren() {
    Scale::update(width(), height());
    Page *cur = nav_->currentPage();
    bool showTop = cur ? cur->showsTopBar() : true;
    bool showMini = cur ? cur->showsMiniPlayer() : true;

    int topH = showTop ? topBar_->preferredHeight() : 0;
    int miniH = showMini ? mini_->preferredHeight() : 0;

    topBar_->setVisible(showTop);
    if (showTop) topBar_->setGeometry(0, 0, width(), topH);

    mini_->setVisible(showMini);
    if (showMini) mini_->setGeometry(0, height() - miniH, width(), miniH);

    int navH = qMax(10, height() - topH - miniH);
    nav_->setGeometry(0, topH, width(), navH);

    if (ctxMenu_->isVisible()) ctxMenu_->setGeometry(0, 0, width(), height());
    if (dialog_->isVisible()) dialog_->setGeometry(0, 0, width(), height());
    if (pocketLock_->isVisible()) pocketLock_->setGeometry(0, 0, width(), height());
    if (idleOverlay_->isVisible()) idleOverlay_->setGeometry(0, 0, width(), height());

    if (cur) cur->relayout();
    raiseSystemOverlays();
}

void AppShell::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    layoutChildren();
}

void AppShell::ensureBackgroundCache() {
    Theme th = Theme::current();
    quint32 key = ((quint32)th.style << 24) ^ ((quint32)th.dark << 23) ^
                  (quint32)th.bgTop.rgb() ^ ((quint32)th.bgBottom.rgb() * 3U);
    if (!bgCache_.isNull() && bgCache_.size() == size() && bgStyleKey_ == key) return;
    bgStyleKey_ = key;
    if (width() <= 0 || height() <= 0) return;
    bgCache_ = QPixmap(size());
    QPainter bp(&bgCache_);
    if (th.hasGradient) {
        QLinearGradient g(0, 0, 0, height());
        g.setColorAt(0.0, th.bgTop);
        g.setColorAt(1.0, th.bgBottom);
        bp.fillRect(rect(), g);
    } else {
        bp.fillRect(rect(), th.bg);
    }
}

void AppShell::paintEvent(QPaintEvent *e) {
    Theme th = Theme::current();
    QPainter p(this);
    if (th.hasGradient) {
        ensureBackgroundCache();
        QRect r = e ? e->rect().intersected(rect()) : rect();
        if (!bgCache_.isNull() && !r.isEmpty()) {
            p.drawPixmap(r, bgCache_, r);
        }
    } else {
        p.fillRect(e ? e->rect() : rect(), th.bg);
    }

    if (Settings::instance().showFps) {
        ++fpsFrames_;
        int elapsed = fpsClock_.elapsed();
        if (elapsed >= 500) {
            currentFps_ = fpsFrames_ * 1000 / qMax(1, elapsed);
            fpsFrames_ = 0;
            fpsClock_.restart();
        }
        p.setFont(Scale::font(th.fontCaption, true));
        p.setPen(th.accent);
        p.drawText(QRect(Scale::px(4), Scale::px(2), Scale::px(70), Scale::px(20)),
                   Qt::AlignLeft | Qt::AlignTop,
                   QString::fromLatin1("%1 FPS").arg(currentFps_));
    }
}

void AppShell::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Back || e->key() == Qt::Key_Escape) {
        navigateBack();
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}

void AppShell::collectAllLintItems(QVector<HitTarget> &hits, QVector<TextItem> &texts) const {
    if (pocketLock_->isVisible()) {
        pocketLock_->collectLintItems(hits, texts);
        volOverlay_->collectLintItems(hits, texts);
        return;
    }
    if (idleOverlay_->isVisible()) {
        idleOverlay_->collectLintItems(hits, texts);
        volOverlay_->collectLintItems(hits, texts);
        return;
    }
    if (dialog_->isVisible()) {
        dialog_->collectLintItems(hits, texts);
        volOverlay_->collectLintItems(hits, texts);
        return;
    }
    if (ctxMenu_->isVisible()) {
        ctxMenu_->collectLintItems(hits, texts);
        volOverlay_->collectLintItems(hits, texts);
        return;
    }

    if (topBar_->isVisible()) topBar_->collectLintItems(hits, texts);
    if (mini_->isVisible()) mini_->collectLintItems(hits, texts);
    Page *cur = nav_->currentPage();
    if (cur) {
        QPoint off = nav_->pos();
        const QVector<HitTarget> &ph = cur->hitTargets();
        for (int i = 0; i < ph.size(); ++i) {
            HitTarget h = ph[i];
            h.rect.translate(off);
            hits.append(h);
        }
        const QVector<TextItem> &pt = cur->textItems();
        for (int i = 0; i < pt.size(); ++i) {
            TextItem t = pt[i];
            t.rect.translate(off);
            texts.append(t);
        }
    }
    volOverlay_->collectLintItems(hits, texts);
}

} // namespace cr
