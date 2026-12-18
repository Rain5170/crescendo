#include "platform/VolumeKeys.h"
#include "platform/VolumeController.h"
#include "core/Log.h"
#include "core/Settings.h"

#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QLineEdit>

#ifdef __SYMBIAN32__
#include <e32base.h>
#include <remconinterfaceselector.h>
#include <remconcoreapitarget.h>
#include <remconcoreapitargetobserver.h>
#endif

namespace cr {

#ifdef __SYMBIAN32__
class VolumeKeysSymbianImpl : public CBase, public MRemConCoreApiTargetObserver {
public:
    static VolumeKeysSymbianImpl *NewL(VolumeKeys *owner) {
        VolumeKeysSymbianImpl *self = new (ELeave) VolumeKeysSymbianImpl(owner);
        CleanupStack::PushL(self);
        self->ConstructL();
        CleanupStack::Pop(self);
        return self;
    }

    ~VolumeKeysSymbianImpl() {
        // CRemConInterfaceSelector owns iTarget.
        delete iSelector;
        iSelector = 0;
        iTarget = 0;
    }

    void MrccatoCommand(TRemConCoreApiOperationId aOperationId,
                        TRemConCoreApiButtonAction aButtonAct) {
        // Acknowledge command to RemCon server immediately so no queue stalls
        // and only one response is ever outstanding.
        if (iTarget) {
            TRequestStatus status;
            iTarget->SendResponse(status, aOperationId, KErrNone);
            User::WaitForRequest(status);
        }

        if (!owner_) return;
        switch (aOperationId) {
            case ERemConCoreApiVolumeUp:
                owner_->handleRemConVolume(+1, (int)aButtonAct);
                break;
            case ERemConCoreApiVolumeDown:
                owner_->handleRemConVolume(-1, (int)aButtonAct);
                break;
            case ERemConCoreApiMute:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    VolumeController::instance().toggleMute(true);
                }
                break;
            case ERemConCoreApiPausePlayFunction:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionPlayPause, true);
                }
                break;
            case ERemConCoreApiPlay:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionPlay, false);
                }
                break;
            case ERemConCoreApiPause:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionPause, false);
                }
                break;
            case ERemConCoreApiStop:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionStop, false);
                }
                break;
            case ERemConCoreApiForward:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionNext, false);
                }
                break;
            case ERemConCoreApiBackward:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionPrev, false);
                }
                break;
            case ERemConCoreApiFastForward:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionFastForward, false);
                }
                break;
            case ERemConCoreApiRewind:
                if (aButtonAct == ERemConCoreApiButtonClick ||
                    aButtonAct == ERemConCoreApiButtonPress) {
                    owner_->handleRemConMedia(VolumeKeys::ActionRewind, false);
                }
                break;
            default:
                break;
        }
    }

    void MrccatoPlay(TRemConCoreApiPlaybackSpeed /*aSpeed*/,
                     TRemConCoreApiButtonAction aButtonAct) {
        if (iTarget) {
            TRequestStatus status;
            iTarget->PlayResponse(status, KErrNone);
            User::WaitForRequest(status);
        }
        if (owner_ && (aButtonAct == ERemConCoreApiButtonClick ||
                       aButtonAct == ERemConCoreApiButtonPress)) {
            owner_->handleRemConMedia(VolumeKeys::ActionPlay, false);
        }
    }

private:
    explicit VolumeKeysSymbianImpl(VolumeKeys *owner)
        : owner_(owner), iSelector(0), iTarget(0) {}

    void ConstructL() {
        iSelector = CRemConInterfaceSelector::NewL();
        iTarget = CRemConCoreApiTarget::NewL(*iSelector, *this);
        iSelector->OpenTargetL();
    }

    VolumeKeys *owner_;
    CRemConInterfaceSelector *iSelector;
    CRemConCoreApiTarget *iTarget;
};
#else
class VolumeKeysSymbianImpl {
};
#endif

VolumeKeys::VolumeKeys(QObject *parent)
    : QObject(parent),
      symbian_(0),
      repeatTimer_(0),
      clickTimer_(0),
      repeatDir_(0),
      repeatCount_(0),
      pendingClicks_(0),
      remConHasFired_(false),
      installed_(false) {
    repeatTimer_ = new QTimer(this);
    repeatTimer_->setSingleShot(false);
    connect(repeatTimer_, SIGNAL(timeout()), this, SLOT(onRepeatTimeout()));

    clickTimer_ = new QTimer(this);
    clickTimer_->setSingleShot(true);
    connect(clickTimer_, SIGNAL(timeout()), this, SLOT(onClickTimeout()));
}

VolumeKeys::~VolumeKeys() {
    stop();
}

void VolumeKeys::start() {
    if (!installed_ && QCoreApplication::instance()) {
        QCoreApplication::instance()->installEventFilter(this);
        installed_ = true;
        Log::info(QLatin1String("VolumeKeys: global qApp eventFilter installed"));
    }

#ifdef __SYMBIAN32__
    if (!symbian_) {
        TRAPD(err, {
            symbian_ = VolumeKeysSymbianImpl::NewL(this);
        });
        if (err != KErrNone) {
            Log::warn(QString::fromLatin1("VolumeKeys: RemCon init failed with %1; falling back to Qt key events").arg(err));
            symbian_ = 0;
        } else {
            Log::info(QLatin1String("VolumeKeys: Symbian RemCon target opened"));
        }
    }
#endif
}

void VolumeKeys::stop() {
    repeatTimer_->stop();
    clickTimer_->stop();
    if (installed_ && QCoreApplication::instance()) {
        QCoreApplication::instance()->removeEventFilter(this);
        installed_ = false;
    }
#ifdef __SYMBIAN32__
    if (symbian_) {
        delete symbian_;
        symbian_ = 0;
    }
#endif
}

bool VolumeKeys::isSymbianRemConActive() const {
    return symbian_ != 0;
}

void VolumeKeys::handleRemConVolume(int dir, int buttonAct) {
    lastRemConVolTime_.start();
    remConHasFired_ = true;

#ifdef __SYMBIAN32__
    if (buttonAct == ERemConCoreApiButtonRelease) {
        repeatTimer_->stop();
        repeatDir_ = 0;
        return;
    }
    if (dir > 0) VolumeController::instance().stepUp(true);
    else         VolumeController::instance().stepDown(true);

    if (buttonAct == ERemConCoreApiButtonPress) {
        repeatDir_ = dir;
        repeatCount_ = 0;
        repeatTimer_->stop();
        repeatTimer_->setInterval(400);
        repeatTimer_->start();
    } else {
        repeatTimer_->stop();
        repeatDir_ = 0;
        repeatCount_ = 0;
    }
#else
    (void)dir; (void)buttonAct;
#endif
}

void VolumeKeys::onRepeatTimeout() {
    if (repeatDir_ == 0 || ++repeatCount_ > 25) {
        repeatTimer_->stop();
        repeatDir_ = 0;
        repeatCount_ = 0;
        return;
    }
    lastRemConVolTime_.start();
    if (repeatDir_ > 0) VolumeController::instance().stepUp(true);
    else                VolumeController::instance().stepDown(true);
    if (repeatTimer_->interval() != 120) {
        repeatTimer_->setInterval(120);
    }
}

void VolumeKeys::handleRemConMedia(MediaAction act, bool isPausePlayClick) {
    if (isPausePlayClick && Settings::instance().headsetDoubleClickNext) {
        ++pendingClicks_;
        if (pendingClicks_ >= 2) {
            clickTimer_->stop();
            pendingClicks_ = 0;
            emit mediaCommand((int)ActionNext);
            return;
        }
        clickTimer_->start(320);
        return;
    }
    emit mediaCommand((int)act);
}

void VolumeKeys::onClickTimeout() {
    if (pendingClicks_ > 0) {
        pendingClicks_ = 0;
        emit mediaCommand((int)ActionPlayPause);
    }
}

bool VolumeKeys::eventFilter(QObject *watched, QEvent *event) {
    (void)watched;
    if (event->type() == QEvent::KeyPress) {
        QKeyEvent *ke = static_cast<QKeyEvent*>(event);
        int k = ke->key();

        if (k == Qt::Key_VolumeUp || k == Qt::Key_VolumeDown) {
            if (remConHasFired_ && lastRemConVolTime_.elapsed() < 150) {
                return true; // already handled by RemCon
            }
            if (k == Qt::Key_VolumeUp) VolumeController::instance().stepUp(true);
            else                       VolumeController::instance().stepDown(true);
            return true;
        }
        if (k == Qt::Key_VolumeMute) {
            VolumeController::instance().toggleMute(true);
            return true;
        }

#ifndef __SYMBIAN32__
        if (k == Qt::Key_PageUp || k == Qt::Key_F8) {
            VolumeController::instance().stepUp(true);
            return true;
        }
        if (k == Qt::Key_PageDown || k == Qt::Key_F7) {
            VolumeController::instance().stepDown(true);
            return true;
        }
        if (k == Qt::Key_Plus || k == Qt::Key_Equal || k == Qt::Key_Minus) {
            QWidget *fw = QApplication::focusWidget();
            if (!qobject_cast<QLineEdit*>(fw)) {
                if (k == Qt::Key_Minus) VolumeController::instance().stepDown(true);
                else                    VolumeController::instance().stepUp(true);
                return true;
            }
        }
#endif
    }
    return false;
}

} // namespace cr
