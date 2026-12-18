#include "platform/CallMonitor.h"
#include "core/Log.h"

#ifdef __SYMBIAN32__
#include <e32base.h>
#include <etel3rdparty.h>
#endif

namespace cr {

#ifdef __SYMBIAN32__
class CallMonitorSymbianImpl : public CActive {
public:
    static CallMonitorSymbianImpl *NewL(CallMonitor *owner) {
        CallMonitorSymbianImpl *self = new (ELeave) CallMonitorSymbianImpl(owner);
        CleanupStack::PushL(self);
        self->ConstructL();
        CleanupStack::Pop(self);
        return self;
    }

    ~CallMonitorSymbianImpl() {
        Cancel();
        delete iTelephony;
        iTelephony = 0;
    }

protected:
    void DoCancel() {
        if (iTelephony) {
            iTelephony->CancelAsync(CTelephony::EVoiceLineStatusChangeCancel);
        }
    }

    void RunL() {
        if (iStatus.Int() == KErrNone) {
            bool active = (iLineStatus.iStatus != CTelephony::EStatusIdle &&
                           iLineStatus.iStatus != CTelephony::EStatusUnknown);
            if (owner_) owner_->onSymbianCallState(active);
        }
        if (iStatus.Int() != KErrCancel && iTelephony) {
            Watch();
        }
    }

private:
    explicit CallMonitorSymbianImpl(CallMonitor *owner)
        : CActive(EPriorityStandard),
          owner_(owner),
          iTelephony(0),
          iLineStatusPckg(iLineStatus) {
        CActiveScheduler::Add(this);
    }

    void ConstructL() {
        iTelephony = CTelephony::NewL();
        Watch();
    }

    void Watch() {
        if (!IsActive() && iTelephony) {
            iTelephony->NotifyChange(iStatus, CTelephony::EVoiceLineStatusChange, iLineStatusPckg);
            SetActive();
        }
    }

    CallMonitor *owner_;
    CTelephony *iTelephony;
    CTelephony::TCallStatusV1 iLineStatus;
    CTelephony::TCallStatusV1Pckg iLineStatusPckg;
};
#else
class CallMonitorSymbianImpl {};
#endif

CallMonitor::CallMonitor(QObject *parent)
    : QObject(parent), impl_(0), inCall_(false) {
}

CallMonitor::~CallMonitor() {
    stop();
}

void CallMonitor::start() {
#ifdef __SYMBIAN32__
    if (!impl_) {
        TRAPD(err, {
            impl_ = CallMonitorSymbianImpl::NewL(this);
        });
        if (err != KErrNone) {
            Log::warn(QString::fromLatin1("CallMonitor: CTelephony init failed (%1)").arg(err));
            impl_ = 0;
        }
    }
#endif
}

void CallMonitor::stop() {
#ifdef __SYMBIAN32__
    if (impl_) {
        delete impl_;
        impl_ = 0;
    }
#endif
}

void CallMonitor::onSymbianCallState(bool active) {
    if (active == inCall_) return;
    inCall_ = active;
    if (inCall_) emit callStarted();
    else         emit callEnded();
}

} // namespace cr
