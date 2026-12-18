#include <QApplication>
#include <QStringList>
#include <QTextCodec>
#include <QTime>
#include <QTimer>
#include <cstdio>

#include "core/Log.h"
#include "core/Paths.h"
#include "core/Settings.h"
#include "core/AppStrings.h"
#include "platform/VolumeController.h"
#include "platform/VolumeKeys.h"
#include "platform/CallMonitor.h"
#include "ui/ShotTour.h"
#include "ui/AppController.h"
#include "ui/widgets/AppShell.h"
#include "ui/pages/HomePage.h"
#include "library/Scanner.h"
#include "library/LibraryIndex.h"
#include "audio/AudioEngine.h"
#include "dsp/DspChain.h"

using namespace cr;

static QString argValue(const QStringList &args, const QString &flag) {
    int idx = args.indexOf(flag);
    if (idx >= 0 && idx + 1 < args.size()) return args[idx + 1];
    return QString();
}

static int runCliBench() {
    const int totalFrames = 441000;
    const int chunkFrames = 2048;
    QVector<qint32> inBuf(chunkFrames * 2);
    QVector<qint16> outBuf(chunkFrames * 2);
    for (int i = 0; i < chunkFrames * 2; ++i) {
        inBuf[i] = ((i * 19937) % 1000000) - 500000;
    }
    DspChain chain;
    chain.setSampleRate(44100);
    chain.setMasterEnabled(true);
    chain.setEqMode(0);
    static const int kBands[7] = { 4, 2, 0, -1, 2, 3, 2 };
    chain.graphicEq().setAllGains(kBands);
    chain.dre().setLevel(2);
    chain.hrtf().configure(2, 68, 40, 26);
    QTime t;
    t.start();
    int done = 0;
    while (done < totalFrames) {
        int n = qMin(chunkFrames, totalFrames - done);
        chain.processToInt16(inBuf.data(), n, outBuf.data());
        done += n;
    }
    int elapsedMs = qMax(1, t.elapsed());
    printf("DSP_BENCH pipeline=GEQ7+DRE2+HRTF(Room)+Limiter frames=441000 elapsed_ms=%d cpu_pct=%.2f%%\n",
           elapsedMs, (double)elapsedMs * 100.0 / 10000.0);
    fflush(stdout);
    return 0;
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setOrganizationName(QLatin1String("Crescendo"));
    app.setApplicationName(QLatin1String("Crescendo"));

    QTextCodec *utf8 = QTextCodec::codecForName("UTF-8");
    if (utf8) {
        QTextCodec::setCodecForCStrings(utf8);
        QTextCodec::setCodecForTr(utf8);
        QTextCodec::setCodecForLocale(utf8);
    }
    qsrand((uint)QTime::currentTime().msec());

    QStringList args = app.arguments();
    QString dataOverride = argValue(args, QLatin1String("--data"));
    QString musicOverride = argValue(args, QLatin1String("--music"));
    QString shotDir = argValue(args, QLatin1String("--shot"));
    QString sizeStr = argValue(args, QLatin1String("--size"));
    QString themeArg = argValue(args, QLatin1String("--theme"));
    QString langArg = argValue(args, QLatin1String("--lang"));
    QString soakStr = argValue(args, QLatin1String("--soak"));
    bool lightFlag = args.contains(QLatin1String("--light"));
    bool nullAudioFlag = args.contains(QLatin1String("--null-audio"));
    bool benchFlag = args.contains(QLatin1String("--bench"));

    Paths::init(dataOverride, musicOverride);
    Log::init(Paths::logsDir());
    Log::info(QLatin1String("Crescendo v2 starting"));

    Settings &st = Settings::instance();
    st.load();
    if (themeArg == QLatin1String("metro")) st.theme = Settings::Metro;
    else if (themeArg == QLatin1String("walkman")) st.theme = Settings::Walkman;
    if (lightFlag) st.darkMode = false;
    if (langArg == QLatin1String("en")) st.language = Settings::LangEn;

    if (benchFlag) {
        int brc = runCliBench();
        Log::shutdown();
        return brc;
    }

    VolumeController::instance().loadFromSettings();

    AppShell shell;
    Log::info(QLatin1String("startup: shell ready"));
    HomePage *home = new HomePage(&shell);
    AppController ctrl(&shell, nullAudioFlag || !shotDir.isEmpty());
    Log::info(QLatin1String("startup: controller ready"));
    QObject::connect(home, SIGNAL(entryActivated(int)), &ctrl, SLOT(onHomeEntry(int)));
    shell.navStack()->setRoot(home);
    ctrl.initialize(shotDir.isEmpty() && soakStr.isEmpty());

    VolumeKeys volumeKeys(&app);
    volumeKeys.start();
    QObject::connect(&volumeKeys, SIGNAL(mediaCommand(int)), &ctrl, SLOT(onMediaCommand(int)));

    CallMonitor callMonitor(&app);
    callMonitor.start();
    QObject::connect(&callMonitor, SIGNAL(callStarted()), &ctrl, SLOT(onCallStarted()));
    QObject::connect(&callMonitor, SIGNAL(callEnded()), &ctrl, SLOT(onCallEnded()));

    if (!shotDir.isEmpty()) {
        shell.setIdleTimerEnabled(false);
        shell.show();
        int rc = ShotTour::run(&shell, &ctrl, shotDir);
        Log::shutdown();
        return rc;
    }

    if (!soakStr.isEmpty()) {
        int sec = soakStr.toInt();
        if (sec < 5) sec = 5;
        shell.setIdleTimerEnabled(false);
        ctrl.startLibraryScan();
        ctrl.scanner()->wait(30000);
        QApplication::processEvents();
        if (ctrl.library()->trackCount() == 0 && !ctrl.scanner()->results().isEmpty()) {
            ctrl.library()->replaceTracks(ctrl.scanner()->results());
        }
        if (ctrl.library()->trackCount() > 0) {
            QVector<int> idxs = ctrl.library()->allTrackIndices(LibraryIndex::SortTitle);
            QVector<TrackInfo> tracks;
            for (int i = 0; i < idxs.size(); ++i) tracks.append(ctrl.library()->trackAt(idxs[i]));
            ctrl.engine()->setPlaybackMode(AudioEngine::ListLoop);
            ctrl.playTracks(tracks, 0);
        }
        QTimer::singleShot(sec * 1000, &app, SLOT(quit()));
    }

#ifdef __SYMBIAN32__
    shell.applyOrientation();
    shell.showFullScreen();
#else
    int w = 360, h = 640;
    if (!sizeStr.isEmpty() && sizeStr.contains(QLatin1Char('x'))) {
        QStringList p = sizeStr.split(QLatin1Char('x'));
        if (p.size() == 2) {
            int pw = p[0].toInt(), ph = p[1].toInt();
            if (pw >= 240 && ph >= 240) { w = pw; h = ph; }
        }
    }
    shell.resize(w, h);
    shell.show();
#endif

    Log::info(QLatin1String("startup: entering event loop"));
    int rc = app.exec();
    st.save();
    volumeKeys.stop();
    callMonitor.stop();
    Log::info(QLatin1String("Crescendo v2 exited cleanly"));
    Log::shutdown();
    return rc;
}
