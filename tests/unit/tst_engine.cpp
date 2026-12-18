#include <QtTest/QtTest>
#include <QDir>
#include <QSet>

#include "core/Paths.h"
#include "core/Settings.h"
#include "audio/AudioEngine.h"

using namespace cr;

class TestEngine : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        Paths::init(QDir::tempPath() + QLatin1String("/crescendo_test_eng"));
        Settings::instance().load();
        Settings::instance().gapless = true;
        Settings::instance().resumeOnStart = true;
        Settings::instance().save();
    }

    void testGaplessAndModes() {
        AudioEngine eng(true, true); // NullSink fast
        QVector<QueueTrack> q;
        for (int i = 1; i <= 3; ++i) {
            QueueTrack t;
            t.path = QString::fromLatin1("E:/crescendo_testdata/gapless/gapless_%1.flac").arg(i, 2, 10, QLatin1Char('0'));
            t.title = QString::fromLatin1("Part %1").arg(i);
            q.append(t);
        }
        eng.setPlaybackMode(AudioEngine::Sequential);
        eng.setQueue(q, 0, true);

        // Drain all 3 gapless 2s tracks (6s * 44100 = 264600 frames)
        for (int step = 0; step < 300; ++step) {
            QTest::qWait(5);
            eng.stepNullSinkForTest(2048);
            if (eng.state() == AudioEngine::Stopped && step > 10) break;
        }
        QCOMPARE(eng.state(), AudioEngine::Stopped);
        QCOMPARE(eng.underrunCount(), 0);

        // Test Shuffle bag non-repeating over one round
        eng.setPlaybackMode(AudioEngine::Shuffle);
        eng.setQueue(q, 0, true);
        QSet<int> seen;
        seen.insert(eng.queueIndex());
        for (int i = 0; i < 2; ++i) {
            eng.next(true);
            seen.insert(eng.queueIndex());
        }
        QCOMPARE(seen.size(), 3);
        eng.stop();
    }

    void testCorruptSkipAndSessionRestore() {
        AudioEngine eng(true, true);
        QVector<QueueTrack> q;
        QueueTrack b1; b1.path = QLatin1String("E:/crescendo_testdata/corrupt/zero.mp3"); q.append(b1);
        QueueTrack b2; b2.path = QLatin1String("E:/crescendo_testdata/corrupt/garbage.flac"); q.append(b2);
        QueueTrack good; good.path = QLatin1String("E:/crescendo_testdata/decoders/wav_16_44k.wav"); q.append(good);

        eng.setPlaybackMode(AudioEngine::Sequential);
        eng.setQueue(q, 0, true);
        for (int i = 0; i < 40; ++i) {
            QTest::qWait(25);
            if (eng.queueIndex() == 2) break;
        }
        QCOMPARE(eng.queueIndex(), 2);
        eng.pause();
        eng.saveSessionNow();

        AudioEngine eng2(true, true);
        QVERIFY(eng2.restoreSession());
        QCOMPARE(eng2.queue().size(), 3);
        QCOMPARE(eng2.queueIndex(), 2);
    }
};

QTEST_MAIN(TestEngine)
#include "tst_engine.moc"
