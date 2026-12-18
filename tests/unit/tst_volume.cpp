#include <QtTest/QtTest>
#include <QApplication>
#include <QDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QTimer>

#include "core/Paths.h"
#include "core/Settings.h"
#include "platform/VolumeController.h"
#include "platform/VolumeKeys.h"
#include "ui/AppController.h"
#include "ui/widgets/AppShell.h"
#include "ui/widgets/ContextMenu.h"
#include "ui/widgets/ModalDialog.h"
#include "ui/widgets/PocketLock.h"
#include "ui/widgets/IdleOverlay.h"
#include "ui/pages/HomePage.h"
#include "ui/pages/SearchPage.h"
#include "ui/pages/SettingsPage.h"
#include "audio/AudioEngine.h"
#include "library/LibraryIndex.h"

using namespace cr;

class TestVolume : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        Paths::init(QDir::tempPath() + QLatin1String("/crescendo_test_vol"));
        Settings::instance().load();
        VolumeController::instance().loadFromSettings();
    }

    void testStepAndSplit() {
        VolumeController &vc = VolumeController::instance();
        vc.setStepSize(5);
        vc.setMuted(false, false);
        vc.setLevel(50, false);
        QCOMPARE(vc.level(), 50);

        vc.stepUp(false);
        QCOMPARE(vc.level(), 55);
        vc.stepDown(false);
        QCOMPARE(vc.level(), 50);

        int hw = 0, sw = 0;
        vc.computeSplitVolume(10, hw, sw);
        QCOMPARE(hw, 5);
        QCOMPARE(sw, 32768);

        vc.setLevel(15, false); // target = 1.5 -> hw=2, sw=0.75 * 32768 = 24576
        vc.computeSplitVolume(10, hw, sw);
        QCOMPARE(hw, 2);
        QVERIFY(qAbs(sw - 24576) <= 2);

        vc.setMuted(true, false);
        vc.computeSplitVolume(10, hw, sw);
        QCOMPARE(hw, 0);
        QCOMPARE(sw, 0);
        vc.setMuted(false, false);
    }

    void testKeysWithShellOverlayAndDialog() {
        AppShell shell;
        HomePage *home = new HomePage(&shell);
        shell.navStack()->setRoot(home);
        shell.resize(360, 640);
        shell.show();
        QApplication::processEvents();

        VolumeKeys vk(qApp);
        vk.start();

        VolumeController &vc = VolumeController::instance();
        vc.setStepSize(5);
        vc.setLevel(40, false);

        // 1. Key_VolumeUp on home page opens overlay and raises volume
        QKeyEvent up1(QEvent::KeyPress, Qt::Key_VolumeUp, Qt::NoModifier);
        QApplication::sendEvent(home, &up1);
        QApplication::processEvents();
        QCOMPARE(vc.level(), 45);
        QVERIFY(shell.volumeOverlay()->isVisible());

        // 2. Key_VolumeDown while VolumeOverlay is visible still changes volume
        QKeyEvent dn1(QEvent::KeyPress, Qt::Key_VolumeDown, Qt::NoModifier);
        QApplication::sendEvent(shell.volumeOverlay(), &dn1);
        QApplication::processEvents();
        QCOMPARE(vc.level(), 40);

        // 3. Key_VolumeUp while a QLineEdit has focus still changes volume
        QLineEdit edit(&shell);
        edit.show();
        edit.setFocus();
        QApplication::processEvents();
        QKeyEvent up2(QEvent::KeyPress, Qt::Key_VolumeUp, Qt::NoModifier);
        QApplication::sendEvent(&edit, &up2);
        QCOMPARE(vc.level(), 45);

        // 4. Key_VolumeUp while a modal QDialog is running exec() still changes volume
        QDialog dlg(&shell);
        QTimer::singleShot(40, this, SLOT(sendVolToActiveModal()));
        QTimer::singleShot(100, &dlg, SLOT(accept()));
        dlg.exec();
        QCOMPARE(vc.level(), 50);

        vk.stop();
    }

    void testVolumeAcrossAllPagesAndOverlays() {
        // Generate valid temp WAV track so engine enters Playing state cleanly
        QString tmpDir = QDir::tempPath() + QLatin1String("/crescendo_test_vol_m4");
        QDir(tmpDir).mkpath(QLatin1String("."));
        QString wavPath = tmpDir + QLatin1String("/tone.wav");
        {
            // Windows Defender / Search Indexer may hold a freshly-created
            // temp file for a few tens of ms after mkpath; retry briefly so
            // this environment-level race never masks a real regression.
            QFile f(wavPath);
            bool opened = false;
            for (int attempt = 0; attempt < 10 && !(opened = f.open(QIODevice::WriteOnly)); ++attempt) {
                QTest::qSleep(100);
            }
            QVERIFY(opened);
            quint32 sr = 44100, frames = 22050, dataBytes = frames * 4, riff = 36 + dataBytes;
            quint32 fmtSz = 16, br = sr * 4;
            quint16 pcm = 1, ch = 2, align = 4, bps = 16;
            f.write("RIFF", 4); f.write((const char*)&riff, 4);
            f.write("WAVEfmt ", 8); f.write((const char*)&fmtSz, 4);
            f.write((const char*)&pcm, 2); f.write((const char*)&ch, 2);
            f.write((const char*)&sr, 4); f.write((const char*)&br, 4);
            f.write((const char*)&align, 2); f.write((const char*)&bps, 2);
            f.write("data", 4); f.write((const char*)&dataBytes, 4);
            f.write(QByteArray(dataBytes, '\0'));
            f.close();
        }

        AppShell shell;
        shell.setIdleTimerEnabled(false);
        HomePage *home = new HomePage(&shell);
        AppController ctrl(&shell, true);
        shell.navStack()->setRoot(home);
        ctrl.initialize(false);
        shell.resize(360, 640);
        shell.show();
        QApplication::processEvents();

        VolumeKeys vk(qApp);
        vk.start();
        VolumeController &vc = VolumeController::instance();
        vc.setStepSize(5);

        // Verify in both Stopped and Playing states
        for (int pass = 0; pass < 2; ++pass) {
            if (pass == 1) {
                TrackInfo ti;
                ti.path = wavPath;
                ti.fileName = QLatin1String("tone.wav");
                ti.title = QLatin1String("Tone");
                ti.sampleRate = 44100; ti.channels = 2; ti.bitsPerSample = 16;
                QVector<TrackInfo> v; v.append(ti);
                ctrl.playTracks(v, 0);
                QApplication::processEvents();
                QCOMPARE((int)ctrl.engine()->state(), (int)AudioEngine::Playing);
            } else {
                ctrl.engine()->stop();
                QApplication::processEvents();
                QCOMPARE((int)ctrl.engine()->state(), (int)AudioEngine::Stopped);
            }

            const int numSteps = 13;
            for (int s = 0; s < numSteps; ++s) {
                switch (s) {
                    case 0: shell.navigateHome(); break;
                    case 1: ctrl.openLibrary(0); break;
                    case 2: ctrl.openNowPlaying(); break;
                    case 3: ctrl.openQueue(); break;
                    case 4: ctrl.openEffects(); break;
                    case 5: {
                        ctrl.openSearch();
                        SearchPage *sp = qobject_cast<SearchPage*>(shell.navStack()->currentPage());
                        QVERIFY(sp != 0);
                        sp->lineEdit()->setFocus();
                        break;
                    }
                    case 6: ctrl.openSettings(); break;
                    case 7: ctrl.openSettingsGroup(SettingsPage::GroupAppearance); break;
                    case 8: ctrl.openCoverFlow(); break;
                    case 9: {
                        TrackInfo dummy; dummy.title = QLatin1String("Ctx"); dummy.fileName = QLatin1String("a.wav");
                        ctrl.showTrackContextMenu(dummy);
                        QVERIFY(shell.contextMenu()->isVisible());
                        break;
                    }
                    case 10: {
                        shell.contextMenu()->closeMenu();
                        shell.modalDialog()->showChoices(1, QLatin1String("T"), QLatin1String("M"), QStringList() << QLatin1String("OK"));
                        QVERIFY(shell.modalDialog()->isVisible());
                        break;
                    }
                    case 11: {
                        shell.modalDialog()->dismiss();
                        shell.showPocketLock();
                        QVERIFY(shell.pocketLock()->isVisible());
                        break;
                    }
                    case 12: {
                        shell.pocketLock()->hide();
                        shell.idleOverlay()->startIdle();
                        QVERIFY(shell.idleOverlay()->isVisible());
                        break;
                    }
                }
                QApplication::processEvents();

                vc.setLevel(50, false);
                QWidget *target = QApplication::focusWidget();
                if (!target) target = shell.navStack()->currentPage();
                if (!target) target = &shell;

                QKeyEvent up(QEvent::KeyPress, Qt::Key_VolumeUp, Qt::NoModifier);
                QApplication::sendEvent(target, &up);
                QApplication::processEvents();
                QCOMPARE(vc.level(), 55);
                QVERIFY(shell.volumeOverlay()->isVisible());
                // Toast or VolumeOverlay sits on top of PocketLock/IdleOverlay/Dialogs
                QObjectList ch = shell.children();
                QVERIFY(ch.indexOf(shell.volumeOverlay()) > ch.indexOf(shell.pocketLock()));
                QVERIFY(ch.indexOf(shell.volumeOverlay()) > ch.indexOf(shell.idleOverlay()));
                QVERIFY(ch.indexOf(shell.volumeOverlay()) > ch.indexOf(shell.contextMenu()));
                QVERIFY(ch.indexOf(shell.volumeOverlay()) > ch.indexOf(shell.modalDialog()));

                // Volume key must NOT unlock PocketLock or dismiss IdleOverlay
                if (s == 11) QVERIFY(shell.pocketLock()->isVisible());
                if (s == 12) QVERIFY(shell.idleOverlay()->isVisible());

                QKeyEvent dn(QEvent::KeyPress, Qt::Key_VolumeDown, Qt::NoModifier);
                QApplication::sendEvent(target, &dn);
                QApplication::processEvents();
                QCOMPARE(vc.level(), 50);
            }
            shell.idleOverlay()->stopIdle();
            shell.pocketLock()->hide();
        }
        vk.stop();
    }

public slots:
    void sendVolToActiveModal() {
        QWidget *w = QApplication::activeModalWidget();
        if (!w) w = QApplication::focusWidget();
        if (w) {
            QKeyEvent up(QEvent::KeyPress, Qt::Key_VolumeUp, Qt::NoModifier);
            QApplication::sendEvent(w, &up);
        }
    }
};

QTEST_MAIN(TestVolume)
#include "tst_volume.moc"
