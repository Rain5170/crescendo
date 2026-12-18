#include "core/Settings.h"
#include "core/Paths.h"
#include <QCoreApplication>
#include <QObject>
#include <QSettings>
#include <QTimerEvent>

namespace cr {

static const int kDefaultPeqFreq[10] = { 31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };

namespace {
class SettingsDebounceHelper : public QObject {
public:
    explicit SettingsDebounceHelper(QObject *parent = 0)
        : QObject(parent), timerId_(0), dirty_(false) {}
    void schedule(int delayMs) {
        dirty_ = true;
        if (timerId_ != 0) killTimer(timerId_);
        timerId_ = startTimer(qMax(100, delayMs));
    }
    void cancel() {
        if (timerId_ != 0) {
            killTimer(timerId_);
            timerId_ = 0;
        }
        dirty_ = false;
    }
    bool isDirty() const { return dirty_; }
protected:
    void timerEvent(QTimerEvent *e) {
        if (e->timerId() == timerId_) {
            killTimer(timerId_);
            timerId_ = 0;
            if (dirty_) {
                dirty_ = false;
                Settings::instance().save();
            }
            return;
        }
        QObject::timerEvent(e);
    }
private:
    int timerId_;
    bool dirty_;
};
} // namespace

static SettingsDebounceHelper *g_saveHelper = 0;

Settings &Settings::instance() {
    static Settings s;
    return s;
}

Settings::Settings() {
    resetDefaults();
}

void Settings::resetDefaults() {
    theme = Metro;
    darkMode = true;
    fontScale = FontStandard;
    idleAnimation = true;
    performanceMode = false;
    showFps = false;

    gapless = true;
    replayGain = RgTrack;
    crossfadeSec = 0;
    resumeOnStart = true;
    hwMp3Decode = false;
    playbackMode = 0;

    volume = 60;
    volumeStep = 5;
    muted = false;
    vibraLevel = VibraMid;
    headsetDoubleClickNext = true;
    eqMode = 0;
    prevManualEqMode = 0;
    smartEqChannel = -1;
    dspMaster = true;
    dreLevel = 0;
    hrtfPreset = 0;
    hrtfWidth = 100;
    hrtfAzimuth = 0;
    hrtfReverb = 25;
    calibrationPath.clear();
    calibrationEnabled = false;
    for (int i = 0; i < 7; ++i) geqBands[i] = 0;
    for (int i = 0; i < 10; ++i) {
        peqFreq[i] = kDefaultPeqFreq[i];
        peqGain[i] = 0;
        peqQ[i] = 14; // 1.4
    }

    scanRoots.clear();
    scanExcludeDirs.clear();
    scanWholeCard = false;
    tagEncoding = EncAuto;
    analysisAsk = true;
    analysisAutoEq = false;

    orientMode = OrientAuto;
    language = LangZh;
}

void Settings::setAutoEqEnabled(bool on) {
    if (on) {
        if (eqMode != 2) {
            prevManualEqMode = (eqMode == 1) ? 1 : 0;
        }
        analysisAutoEq = true;
        eqMode = 2;
    } else {
        analysisAutoEq = false;
        if (eqMode == 2) {
            eqMode = (prevManualEqMode == 1) ? 1 : 0;
        }
    }
}

void Settings::load() {
    resetDefaults();
    QSettings qs(Paths::settingsFile(), QSettings::IniFormat);
    qs.setIniCodec("UTF-8");

    theme = (ThemeStyle)qs.value(QLatin1String("ui/theme"), (int)Metro).toInt();
    darkMode = qs.value(QLatin1String("ui/darkMode"), true).toBool();
    fontScale = (FontScale)qs.value(QLatin1String("ui/fontScale"), (int)FontStandard).toInt();
    idleAnimation = qs.value(QLatin1String("ui/idleAnimation"), true).toBool();
    performanceMode = qs.value(QLatin1String("ui/performanceMode"), false).toBool();
    showFps = qs.value(QLatin1String("ui/showFps"), false).toBool();

    gapless = qs.value(QLatin1String("play/gapless"), true).toBool();
    replayGain = (ReplayGainMode)qs.value(QLatin1String("play/replayGain"), (int)RgTrack).toInt();
    crossfadeSec = qs.value(QLatin1String("play/crossfadeSec"), 0).toInt();
    resumeOnStart = qs.value(QLatin1String("play/resumeOnStart"), true).toBool();
    hwMp3Decode = qs.value(QLatin1String("play/hwMp3Decode"), false).toBool();
    playbackMode = qs.value(QLatin1String("play/mode"), 0).toInt();

    volume = qBound(0, qs.value(QLatin1String("sound/volume"), 60).toInt(), 100);
    volumeStep = qs.value(QLatin1String("sound/volumeStep"), 5).toInt();
    if (volumeStep != 5 && volumeStep != 10) volumeStep = 5;
    muted = qs.value(QLatin1String("sound/muted"), false).toBool();
    vibraLevel = (VibraLevel)qs.value(QLatin1String("sound/vibraLevel"), (int)VibraMid).toInt();
    headsetDoubleClickNext = qs.value(QLatin1String("sound/headsetDoubleClickNext"), true).toBool();

    eqMode = qBound(0, qs.value(QLatin1String("dsp/eqMode"), 0).toInt(), 2);
    prevManualEqMode = qBound(0, qs.value(QLatin1String("dsp/prevManualEqMode"), eqMode == 1 ? 1 : 0).toInt(), 1);
    smartEqChannel = qBound(-1, qs.value(QLatin1String("dsp/smartEqChannel"), -1).toInt(), 5);
    dspMaster = qs.value(QLatin1String("dsp/master"), true).toBool();
    dreLevel = qBound(0, qs.value(QLatin1String("dsp/dreLevel"), 0).toInt(), 3);
    hrtfPreset = qBound(0, qs.value(QLatin1String("dsp/hrtfPreset"), 0).toInt(), 4);
    hrtfWidth = qBound(0, qs.value(QLatin1String("dsp/hrtfWidth"), 100).toInt(), 150);
    hrtfAzimuth = qBound(-90, qs.value(QLatin1String("dsp/hrtfAzimuth"), 0).toInt(), 90);
    hrtfReverb = qBound(0, qs.value(QLatin1String("dsp/hrtfReverb"), 25).toInt(), 100);
    calibrationPath = qs.value(QLatin1String("dsp/calibrationPath")).toString();
    calibrationEnabled = qs.value(QLatin1String("dsp/calibrationEnabled"), false).toBool();

    for (int i = 0; i < 7; ++i)
        geqBands[i] = qBound(-120, qs.value(QString::fromLatin1("dsp/geq%1").arg(i), 0).toInt(), 120);
    for (int i = 0; i < 10; ++i) {
        peqFreq[i] = qBound(20, qs.value(QString::fromLatin1("dsp/peqF%1").arg(i), kDefaultPeqFreq[i]).toInt(), 20000);
        peqGain[i] = qBound(-120, qs.value(QString::fromLatin1("dsp/peqG%1").arg(i), 0).toInt(), 120);
        peqQ[i] = qBound(1, qs.value(QString::fromLatin1("dsp/peqQ%1").arg(i), 14).toInt(), 100);
    }

    QStringList roots = qs.value(QLatin1String("lib/scanRoots")).toStringList();
    if (roots.isEmpty() || !Paths::musicDirOverride().isEmpty())
        scanRoots = Paths::defaultMusicRoots();
    else
        scanRoots = roots;
    scanExcludeDirs = qs.value(QLatin1String("lib/scanExclude")).toStringList();
    scanWholeCard = qs.value(QLatin1String("lib/scanWholeCard"), false).toBool();
    tagEncoding = (TagEncoding)qs.value(QLatin1String("lib/tagEncoding"), (int)EncAuto).toInt();
    analysisAsk = qs.value(QLatin1String("analysis/ask"), true).toBool();
    analysisAutoEq = qs.value(QLatin1String("analysis/autoEq"), false).toBool();

    if (analysisAutoEq) eqMode = 2;
    else if (eqMode == 2) analysisAutoEq = true;

    orientMode = (OrientMode)qs.value(QLatin1String("screen/orientMode"), (int)OrientAuto).toInt();
    language = (Language)qs.value(QLatin1String("ui/language"), (int)LangZh).toInt();
    if (g_saveHelper) g_saveHelper->cancel();
}

void Settings::saveSoon(int delayMs) {
    QCoreApplication *app = QCoreApplication::instance();
    if (!app) {
        save();
        return;
    }
    if (!g_saveHelper) {
        g_saveHelper = new SettingsDebounceHelper(app);
    }
    g_saveHelper->schedule(delayMs);
}

void Settings::flushPendingSave() {
    if (g_saveHelper && g_saveHelper->isDirty()) {
        g_saveHelper->cancel();
        save();
    }
}

void Settings::save() {
    if (g_saveHelper) g_saveHelper->cancel();
    QSettings qs(Paths::settingsFile(), QSettings::IniFormat);
    qs.setIniCodec("UTF-8");

    qs.setValue(QLatin1String("ui/theme"), (int)theme);
    qs.setValue(QLatin1String("ui/darkMode"), darkMode);
    qs.setValue(QLatin1String("ui/fontScale"), (int)fontScale);
    qs.setValue(QLatin1String("ui/idleAnimation"), idleAnimation);
    qs.setValue(QLatin1String("ui/performanceMode"), performanceMode);
    qs.setValue(QLatin1String("ui/showFps"), showFps);

    qs.setValue(QLatin1String("play/gapless"), gapless);
    qs.setValue(QLatin1String("play/replayGain"), (int)replayGain);
    qs.setValue(QLatin1String("play/crossfadeSec"), crossfadeSec);
    qs.setValue(QLatin1String("play/resumeOnStart"), resumeOnStart);
    qs.setValue(QLatin1String("play/hwMp3Decode"), hwMp3Decode);
    qs.setValue(QLatin1String("play/mode"), playbackMode);

    qs.setValue(QLatin1String("sound/volume"), volume);
    qs.setValue(QLatin1String("sound/volumeStep"), volumeStep);
    qs.setValue(QLatin1String("sound/muted"), muted);
    qs.setValue(QLatin1String("sound/vibraLevel"), (int)vibraLevel);
    qs.setValue(QLatin1String("sound/headsetDoubleClickNext"), headsetDoubleClickNext);

    qs.setValue(QLatin1String("dsp/eqMode"), eqMode);
    qs.setValue(QLatin1String("dsp/prevManualEqMode"), prevManualEqMode);
    qs.setValue(QLatin1String("dsp/smartEqChannel"), smartEqChannel);
    qs.setValue(QLatin1String("dsp/master"), dspMaster);
    qs.setValue(QLatin1String("dsp/dreLevel"), dreLevel);
    qs.setValue(QLatin1String("dsp/hrtfPreset"), hrtfPreset);
    qs.setValue(QLatin1String("dsp/hrtfWidth"), hrtfWidth);
    qs.setValue(QLatin1String("dsp/hrtfAzimuth"), hrtfAzimuth);
    qs.setValue(QLatin1String("dsp/hrtfReverb"), hrtfReverb);
    qs.setValue(QLatin1String("dsp/calibrationPath"), calibrationPath);
    qs.setValue(QLatin1String("dsp/calibrationEnabled"), calibrationEnabled);

    for (int i = 0; i < 7; ++i)
        qs.setValue(QString::fromLatin1("dsp/geq%1").arg(i), geqBands[i]);
    for (int i = 0; i < 10; ++i) {
        qs.setValue(QString::fromLatin1("dsp/peqF%1").arg(i), peqFreq[i]);
        qs.setValue(QString::fromLatin1("dsp/peqG%1").arg(i), peqGain[i]);
        qs.setValue(QString::fromLatin1("dsp/peqQ%1").arg(i), peqQ[i]);
    }

    if (Paths::musicDirOverride().isEmpty())
        qs.setValue(QLatin1String("lib/scanRoots"), scanRoots);
    qs.setValue(QLatin1String("lib/scanExclude"), scanExcludeDirs);
    qs.setValue(QLatin1String("analysis/ask"), analysisAsk);
    qs.setValue(QLatin1String("analysis/autoEq"), analysisAutoEq);
    qs.setValue(QLatin1String("lib/scanWholeCard"), scanWholeCard);
    qs.setValue(QLatin1String("lib/tagEncoding"), (int)tagEncoding);

    qs.setValue(QLatin1String("screen/orientMode"), (int)orientMode);
    qs.setValue(QLatin1String("ui/language"), (int)language);
    qs.sync();
}

} // namespace cr
