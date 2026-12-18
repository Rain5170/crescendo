#include "platform/Vibra.h"
#include "core/Settings.h"

#ifdef __SYMBIAN32__
#include <hwrmvibra.h>
#endif

namespace cr {

Vibra &Vibra::instance() {
    static Vibra v;
    return v;
}

Vibra::Vibra() : impl_(0) {
#ifdef __SYMBIAN32__
    TRAPD(err, {
        impl_ = CHWRMVibra::NewL();
    });
    (void)err;
#endif
}

Vibra::~Vibra() {
#ifdef __SYMBIAN32__
    if (impl_) {
        CHWRMVibra *v = static_cast<CHWRMVibra*>(impl_);
        TRAP_IGNORE(v->StopVibraL());
        delete v;
        impl_ = 0;
    }
#endif
}

void Vibra::pulse(Pattern p) {
    Settings::VibraLevel lvl = Settings::instance().vibraLevel;
    if (lvl == Settings::VibraOff) return;
#ifdef __SYMBIAN32__
    if (!impl_) return;
    CHWRMVibra *v = static_cast<CHWRMVibra*>(impl_);

    // Respect the profile-level vibration switch: stay completely silent.
    if (v->VibraSettings() == CHWRMVibra::EVibraModeOFF) return;

    // Per-pattern intensity only; the duration itself is mapped directly
    // from the user-selected level so the three tiers are clearly distinct:
    //   Low = 5 ms, Mid = 10 ms, High = 15 ms.
    int intensity = 45;
    switch (p) {
        case Tap:       intensity = 40; break;
        case Toggle:    intensity = 55; break;
        case Confirm:   intensity = 70; break;
        case LongPress: intensity = 85; break;
    }
    int dur = 10;
    if (lvl == Settings::VibraLow)       dur = 5;
    else if (lvl == Settings::VibraMid)  dur = 10;
    else if (lvl == Settings::VibraHigh) dur = 15;
    if (lvl == Settings::VibraHigh) intensity = qMin(100, intensity + 20);

    TRAPD(err, v->StartVibraL(dur, intensity));
    if (err == KErrNotSupported) {
        TRAP_IGNORE(v->StartVibraL(dur));
    }
    // KErrInUse simply means a previous pulse is still running: one pulse at a
    // time is exactly the intended behaviour, so it is intentionally ignored.
#else
    (void)p;
#endif
}

} // namespace cr
