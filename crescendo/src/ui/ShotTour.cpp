#include "ui/ShotTour.h"
#include "ui/Scale.h"
#include "ui/Theme.h"
#include "ui/AppController.h"
#include "ui/widgets/AppShell.h"
#include "ui/widgets/ContextMenu.h"
#include "ui/widgets/ModalDialog.h"
#include "ui/widgets/PocketLock.h"
#include "ui/widgets/IdleOverlay.h"
#include "ui/pages/HomePage.h"
#include "ui/pages/LibraryPage.h"
#include "ui/pages/TrackCollectionPage.h"
#include "ui/pages/NowPlayingPage.h"
#include "ui/pages/QueuePage.h"
#include "ui/pages/EffectsDrawer.h"
#include "ui/pages/SearchPage.h"
#include "ui/pages/CoverFlowPage.h"
#include "ui/pages/SettingsPage.h"
#include "library/LibraryIndex.h"
#include "audio/AudioEngine.h"
#include "core/Settings.h"
#include "core/AppStrings.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPixmap>
#include <QTextStream>

namespace cr {

struct ShotConfig {
    int w;
    int h;
    Settings::ThemeStyle style;
    bool dark;
    const char *tag;
};

static QString lintShell(AppShell *shell, const QString &shotName) {
    QVector<HitTarget> hits;
    QVector<TextItem> texts;
    shell->collectAllLintItems(hits, texts);

    QStringList errs;
    int minHit = Scale::minTouchPx();
    int minFont = Scale::minFontPx();
    int edge = Scale::edgeMarginPx();
    int minGap = Scale::minGapPx();
    QRect bounds(0, 0, shell->width(), shell->height());

    for (int i = 0; i < hits.size(); ++i) {
        const HitTarget &h = hits[i];
        if (!bounds.contains(h.rect)) {
            errs << QString::fromLatin1("%1: hit '%2' outside bounds (%3,%4 %5x%6)")
                .arg(shotName, h.name).arg(h.rect.x()).arg(h.rect.y()).arg(h.rect.width()).arg(h.rect.height());
        }
        if (h.rect.width() < minHit || h.rect.height() < minHit) {
            errs << QString::fromLatin1("%1: hit '%2' %3x%4 < min %5")
                .arg(shotName, h.name).arg(h.rect.width()).arg(h.rect.height()).arg(minHit);
        }
        if (!h.allowEdge) {
            if (h.rect.left() < edge || h.rect.right() > shell->width() - 1 - edge) {
                errs << QString::fromLatin1("%1: hit '%2' too close to side edge (%3)").arg(shotName, h.name).arg(edge);
            }
        }
        for (int j = i + 1; j < hits.size(); ++j) {
            const HitTarget &b = hits[j];
            if (h.name.startsWith(QLatin1String("VolumeOverlay")) || b.name.startsWith(QLatin1String("VolumeOverlay")))
                continue;
            QRect ex = h.rect.adjusted(-minGap + 1, -minGap + 1, minGap - 1, minGap - 1);
            if (ex.intersects(b.rect)) {
                errs << QString::fromLatin1("%1: hits '%2' and '%3' overlap or gap < %4")
                    .arg(shotName, h.name, b.name).arg(minGap);
            }
        }
    }

    for (int i = 0; i < texts.size(); ++i) {
        const TextItem &t = texts[i];
        if (t.fontPx < minFont) {
            errs << QString::fromLatin1("%1: text '%2' font %3 < min %4")
                .arg(shotName, t.name).arg(t.fontPx).arg(minFont);
        }
        if (!bounds.contains(t.rect)) {
            errs << QString::fromLatin1("%1: text '%2' outside bounds").arg(shotName, t.name);
        }
    }
    return errs.join(QLatin1String("\n"));
}

static void writeSilentWav(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return;
    const quint32 sr = 44100;
    const quint32 frames = 4410; // 0.1s
    const quint32 dataBytes = frames * 4;
    const quint32 riffBytes = 36 + dataBytes;
    QByteArray hdr;
    hdr.append("RIFF", 4);
    hdr.append((const char*)&riffBytes, 4);
    hdr.append("WAVEfmt ", 8);
    quint32 fmtSz = 16; quint16 pcm = 1, ch = 2; quint32 br = sr * 4; quint16 align = 4, bps = 16;
    hdr.append((const char*)&fmtSz, 4);
    hdr.append((const char*)&pcm, 2);
    hdr.append((const char*)&ch, 2);
    hdr.append((const char*)&sr, 4);
    hdr.append((const char*)&br, 4);
    hdr.append((const char*)&align, 2);
    hdr.append((const char*)&bps, 2);
    hdr.append("data", 4);
    hdr.append((const char*)&dataBytes, 4);
    f.write(hdr);
    QByteArray zeros(dataBytes, '\0');
    f.write(zeros);
    f.close();
}

static void populateTourData(AppController *ctrl, const QDir &d) {
    if (!ctrl || !ctrl->library()) return;
    QString wavPath = d.absoluteFilePath(QLatin1String("tour_sample.wav"));
    writeSilentWav(wavPath);
    if (ctrl->library()->trackCount() == 0) {
        QVector<TrackInfo> demo;
        static const char *const kAlbs[4] = { "Nocturne in C", "Walkman Nights", "Metro Pulse", "Acoustic Morning" };
        static const char *const kArts[4] = { "Clara Lin", "Kei Tanaka", "Signal Ensemble", "M. Vance" };
        for (int i = 0; i < 12; ++i) {
            TrackInfo t;
            t.id = i + 1;
            t.path = wavPath;
            t.cueStartMs = i * 5; // unique key while pointing to valid audio
            t.cueEndMs = -1;
            t.fileName = QString::fromLatin1("demo_%1.wav").arg(i + 1);
            t.folderPath = d.absolutePath();
            t.title = QString::fromLatin1("Track %1 - Horizon").arg(i + 1, 2, 10, QLatin1Char('0'));
            t.artist = QLatin1String(kArts[i % 4]);
            t.album = QLatin1String(kAlbs[i % 4]);
            t.albumKey = t.album.toLower();
            t.genre = (i % 2 == 0) ? QLatin1String("Acoustic") : QLatin1String("Electronic");
            t.year = 2020 + (i % 5);
            t.trackNumber = (i / 4) + 1;
            t.durationMs = 215000 + i * 7000;
            t.sampleRate = 44100;
            t.channels = 2;
            t.bitsPerSample = 16;
            t.bitrateKbps = 1411;
            t.codecName = QLatin1String("WAV");
            demo.append(t);
        }
        ctrl->library()->replaceTracks(demo);
    }
    if (ctrl->engine()->queue().isEmpty() && ctrl->library()->trackCount() > 0) {
        QVector<QueueTrack> q;
        int n = qMin(5, ctrl->library()->trackCount());
        for (int i = 0; i < n; ++i) {
            TrackInfo ti = ctrl->library()->trackAt(i);
            QueueTrack qt;
            qt.path = ti.path;
            qt.title = ti.displayTitle();
            qt.artist = ti.displayArtist();
            qt.album = ti.displayAlbum();
            qt.albumKey = ti.albumKey;
            q.append(qt);
        }
        ctrl->engine()->setQueue(q, 0, false);
    }
}

static void captureAndLint(AppShell *shell, const QDir &d, const QString &fileName, QStringList &allErrs, int &shotCount) {
    shell->toast()->hide();
    QApplication::processEvents();
    QPixmap::grabWidget(shell).save(d.absoluteFilePath(fileName));
    QString err = lintShell(shell, fileName);
    if (!err.isEmpty()) allErrs << err;
    ++shotCount;
}

int ShotTour::run(AppShell *shell, AppController *ctrl, const QString &outDir) {
    QDir d(outDir);
    if (!d.exists()) d.mkpath(QLatin1String("."));

    bool savedPerf = Settings::instance().performanceMode;
    bool savedAutoEq = Settings::instance().analysisAutoEq;
    int savedEqMode = Settings::instance().eqMode;
    Settings::instance().performanceMode = true;
    Page::setLintEnabled(true);
    populateTourData(ctrl, d);

    static const ShotConfig configs[] = {
        { 360, 640, Settings::Metro,   true,  "360x640_metro_dark" },
        { 640, 360, Settings::Metro,   true,  "640x360_metro_dark" },
        { 360, 640, Settings::Walkman, true,  "360x640_walkman_dark" },
        { 640, 360, Settings::Walkman, false, "640x360_walkman_light" },
        { 640, 480, Settings::Metro,   true,  "640x480_metro_dark" },
        { 320, 240, Settings::Walkman, true,  "320x240_walkman_dark" }
    };
    const int nCfg = (int)(sizeof(configs) / sizeof(configs[0]));
    QStringList allErrs;
    int shotCount = 0;

    for (int i = 0; i < nCfg; ++i) {
        const ShotConfig &c = configs[i];
        Settings::instance().theme = c.style;
        Settings::instance().darkMode = c.dark;
        shell->resize(c.w, c.h);
        shell->navigateHome();
        shell->applyTheme();
        shell->volumeOverlay()->hide();

        captureAndLint(shell, d, QString::fromLatin1("%1_home.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

        // Key functional pages across every config
        ctrl->openLibrary(0);
        captureAndLint(shell, d, QString::fromLatin1("%1_library_songs.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

        if (LibraryPage *lp = qobject_cast<LibraryPage*>(shell->navStack()->currentPage())) {
            lp->setCurrentTab(LibraryPage::TabAlbums);
            captureAndLint(shell, d, QString::fromLatin1("%1_library_albums.png").arg(QLatin1String(c.tag)), allErrs, shotCount);
        }

        ctrl->openNowPlaying();
        captureAndLint(shell, d, QString::fromLatin1("%1_nowplaying.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

        ctrl->openEffects();
        captureAndLint(shell, d, QString::fromLatin1("%1_effects.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

        ctrl->openCoverFlow();
        captureAndLint(shell, d, QString::fromLatin1("%1_coverflow.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

        // Detailed walkthrough on the two primary 5800 XM resolutions (360x640 Metro & 640x360 Walkman)
        if (i == 0 || i == 3) {
            ctrl->openQueue();
            captureAndLint(shell, d, QString::fromLatin1("%1_queue.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

            ctrl->openSearch();
            captureAndLint(shell, d, QString::fromLatin1("%1_search.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

            ctrl->openSettings();
            captureAndLint(shell, d, QString::fromLatin1("%1_settings.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

            ctrl->openSettingsGroup(SettingsPage::GroupAppearance);
            captureAndLint(shell, d, QString::fromLatin1("%1_settings_appearance.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

            if (ctrl->library()->trackCount() > 0) {
                ctrl->openAlbum(ctrl->library()->trackAt(0).albumKey);
                captureAndLint(shell, d, QString::fromLatin1("%1_album_detail.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

                ctrl->showTrackContextMenu(ctrl->library()->trackAt(0));
                captureAndLint(shell, d, QString::fromLatin1("%1_context_menu.png").arg(QLatin1String(c.tag)), allErrs, shotCount);
                shell->contextMenu()->closeMenu();
            }

            ctrl->openMoodMap();
            captureAndLint(shell, d, QString::fromLatin1("%1_moodmap.png").arg(QLatin1String(c.tag)), allErrs, shotCount);

            Settings::instance().setAutoEqEnabled(true);
            ctrl->openEffects();
            captureAndLint(shell, d, QString::fromLatin1("%1_effects_smart.png").arg(QLatin1String(c.tag)), allErrs, shotCount);
            Settings::instance().analysisAutoEq = savedAutoEq;
            Settings::instance().eqMode = savedEqMode;

            shell->showPocketLock();
            shell->volumeOverlay()->forceShowForShot(75, false);
            captureAndLint(shell, d, QString::fromLatin1("%1_pocket_lock_vol.png").arg(QLatin1String(c.tag)), allErrs, shotCount);
            shell->pocketLock()->hide();
            shell->volumeOverlay()->hide();

            shell->idleOverlay()->startIdle();
            captureAndLint(shell, d, QString::fromLatin1("%1_idle_overlay.png").arg(QLatin1String(c.tag)), allErrs, shotCount);
            shell->idleOverlay()->stopIdle();
        }
    }

    Settings::instance().performanceMode = savedPerf;
    Settings::instance().analysisAutoEq = savedAutoEq;
    Settings::instance().eqMode = savedEqMode;
    Page::setLintEnabled(false);
    QFile rep(d.absoluteFilePath(QLatin1String("layout_lint_m4.md")));
    if (rep.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&rep);
        ts.setCodec("UTF-8");
        ts << "# M4 Full UI Layout Lint Report (Desktop Qt 4.8)\n\n";
        ts << QString::fromUtf8("Environment label: 桌面 Qt 4.8 构建验证，非 S60 模拟器，待真机确认\n\n");
        ts << "Screenshots audited: " << shotCount << "\n\n";
        if (allErrs.isEmpty()) {
            ts << "Status: PASS (0 violations)\n";
        } else {
            ts << "Status: FAIL (" << allErrs.size() << " violations)\n\n```\n"
               << allErrs.join(QLatin1String("\n")) << "\n```\n";
        }
        rep.close();
    }
    return allErrs.isEmpty() ? 0 : 1;
}

} // namespace cr
