#include <QtTest/QtTest>
#include <QDir>
#include <QFile>
#include <QTextCodec>
#include <QTime>
#include <QTimer>

#include "core/Paths.h"
#include "core/Settings.h"
#include "library/LibraryIndex.h"
#include "library/Scanner.h"
#include "library/CoverCache.h"
#include "analysis/Mood.h"
#include "analysis/MoodAnalyzer.h"

static void writePulseWav(const QString &path, int bpm, int sec) {
    const int sr = 44100;
    const int totalFrames = sr * sec;
    const quint32 dataBytes = (quint32)totalFrames * 4u;
    const quint32 riffBytes = 36u + dataBytes;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    unsigned char hdr[44] = {
        'R','I','F','F', 0,0,0,0, 'W','A','V','E', 'f','m','t',' ',
        16,0,0,0, 1,0, 2,0, 0x44,0xAC,0,0, 0x10,0xB1,2,0, 4,0, 16,0,
        'd','a','t','a', 0,0,0,0
    };
    hdr[4] = (unsigned char)(riffBytes & 0xFF);
    hdr[5] = (unsigned char)((riffBytes >> 8) & 0xFF);
    hdr[6] = (unsigned char)((riffBytes >> 16) & 0xFF);
    hdr[7] = (unsigned char)((riffBytes >> 24) & 0xFF);
    hdr[40] = (unsigned char)(dataBytes & 0xFF);
    hdr[41] = (unsigned char)((dataBytes >> 8) & 0xFF);
    hdr[42] = (unsigned char)((dataBytes >> 16) & 0xFF);
    hdr[43] = (unsigned char)((dataBytes >> 24) & 0xFF);
    f.write((const char *)hdr, 44);

    const int period = qMax(1, (sr * 60) / bpm);
    const int pulseLen = sr / 20; // 50 ms drum burst per beat
    QByteArray chunk(4096 * 4, '\0');
    int pos = 0;
    while (pos < totalFrames) {
        int n = qMin(4096, totalFrames - pos);
        qint16 *dst = (qint16 *)chunk.data();
        for (int i = 0; i < n; ++i) {
            int p = (pos + i) % period;
            qint16 s = (p < pulseLen) ? (((p & 7) < 4) ? 16000 : -16000) : 200;
            dst[i * 2] = s;
            dst[i * 2 + 1] = s;
        }
        f.write(chunk.constData(), n * 4);
        pos += n;
    }
    f.close();
}

using namespace cr;

class TestLibrary : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QTextCodec *utf8 = QTextCodec::codecForName("UTF-8");
        if (utf8) {
            QTextCodec::setCodecForCStrings(utf8);
            QTextCodec::setCodecForTr(utf8);
        }
        Paths::init(QDir::tempPath() + QLatin1String("/crescendo_test_lib"));
        CoverCache::instance().clearAll();
        QFile::remove(Paths::indexFile());
        QFile::remove(Paths::statsFile());
        Settings::instance().load();
    }

    void testScan1000AndIncremental() {
        LibraryIndex idx;
        LibraryScanner scanner(&idx);
        QStringList roots;
        roots << QLatin1String("E:/crescendo_testdata/lib1000");

        QTime t;
        t.start();
        scanner.startScan(roots, false);
        QVERIFY(scanner.wait(60000));
        int coldMs = t.elapsed();
        idx.replaceTracks(scanner.results());
        qDebug() << "1000-track cold scan ms:" << coldMs << "tracks:" << idx.trackCount();
        QVERIFY(idx.trackCount() >= 1003); // 1000 MP3 + 3 CUE virtual tracks
        QVERIFY(coldMs < 60000);

        // Incremental rescan
        QTime t2;
        t2.start();
        scanner.startScan(roots, false);
        QVERIFY(scanner.wait(60000));
        int incMs = t2.elapsed();
        idx.replaceTracks(scanner.results());
        qDebug() << "1000-track incremental scan ms:" << incMs << "tracks:" << idx.trackCount();
        QVERIFY(idx.trackCount() >= 1003);

        // Classifications & Search
        QVERIFY(idx.albums().size() >= 21);
        QVERIFY(idx.artists().size() >= 6);
        QVERIFY(idx.genres().size() >= 4);
        QVERIFY(idx.years().size() >= 10);
        QVERIFY(idx.folders().size() >= 21);

        SearchResults sr = idx.search(QString::fromUtf8("测试歌曲 05-"));
        QCOMPARE(sr.byTitle.size(), 50);

        // Favorites & playback stats
        idx.setFavorite(0, true);
        QCOMPARE(idx.favorites().size(), 1);
        idx.recordStarted(idx.trackAt(1).path, idx.trackAt(1).cueStartMs);
        QCOMPARE(idx.recentPlayed().size(), 1);
        QCOMPARE(idx.mostPlayed().size(), 0); // only completed plays count
        idx.recordCompleted(idx.trackAt(1).path, idx.trackAt(1).cueStartMs);
        QCOMPARE(idx.mostPlayed().size(), 1);

        // Custom playlist CRUD
        QVERIFY(idx.createPlaylist(QString::fromUtf8("测试歌单")));
        QVERIFY(idx.addToPlaylist(QString::fromUtf8("测试歌单"), 0));
        QVERIFY(idx.addToPlaylist(QString::fromUtf8("测试歌单"), 1));
        QCOMPARE(idx.playlistTracks(QString::fromUtf8("测试歌单")).size(), 2);
        QVERIFY(idx.renamePlaylist(QString::fromUtf8("测试歌单"), QString::fromUtf8("重命名歌单")));
        QCOMPARE(idx.playlistTracks(QString::fromUtf8("重命名歌单")).size(), 2);
        QVERIFY(idx.deletePlaylist(QString::fromUtf8("重命名歌单")));

        // Corrupt index recovery
        {
            QFile f(Paths::indexFile());
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("CORRUPT_GARBAGE_BYTES_1234567890");
            f.close();
        }
        LibraryIndex idx2;
        QVERIFY(!idx2.load()); // safely rejects & deletes corrupt file
        QVERIFY(!QFile::exists(Paths::indexFile()));
    }

    void testStatsFlushAndCancel() {
        QFile::remove(Paths::statsFile());
        LibraryIndex idx;
        TrackInfo t;
        t.id = 1;
        t.path = QLatin1String("E:/crescendo_testdata/fake_keep.mp3");
        t.title = QLatin1String("KeepMe");
        idx.replaceTracks(QVector<TrackInfo>() << t);

        idx.setFavorite(0, true);
        idx.recordCompleted(t.path, 0);
        idx.flushPendingStats();
        QVERIFY(idx.save());

        LibraryIndex idxReloaded;
        QVERIFY(idxReloaded.load());
        QCOMPARE(idxReloaded.favorites().size(), 1);
        QCOMPARE(idxReloaded.mostPlayed().size(), 1);

        LibraryScanner scanner(&idxReloaded);
        QSignalSpy spy(&scanner, SIGNAL(scanFinished(bool,int)));
        scanner.startScan(QStringList() << QLatin1String("E:/crescendo_testdata/lib1000"), false);
        QTest::qWait(15);
        scanner.cancelScan();
        QVERIFY(scanner.wait(5000));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toBool(), true);
        // Cancelling a scan must preserve existing library tracks
        QCOMPARE(idxReloaded.trackCount(), 1);
    }

    void testMoodJobLowBpm() {
        QString wav90 = QDir::tempPath() + QLatin1String("/crescendo_90bpm.wav");
        QString wav150 = QDir::tempPath() + QLatin1String("/crescendo_150bpm.wav");
        writePulseWav(wav90, 90, 8);
        writePulseWav(wav150, 150, 8);

        MoodJob j90;
        QVERIFY(j90.begin(wav90));
        while (j90.step()) {}
        QVERIFY(j90.isDone());
        QVERIFY(j90.error().isEmpty());
        MoodPoint p90 = j90.result();

        MoodJob j150;
        QVERIFY(j150.begin(wav150));
        while (j150.step()) {}
        QVERIFY(j150.isDone());
        QVERIFY(j150.error().isEmpty());
        MoodPoint p150 = j150.result();

        qDebug() << "90 BPM arousal:" << p90.arousal << "150 BPM arousal:" << p150.arousal;
        QVERIFY(p90.arousal >= 0 && p90.arousal <= 1000);
        QVERIFY(p150.arousal >= 0 && p150.arousal <= 1000);
        QVERIFY(p90.arousal < p150.arousal);

        QFile::remove(wav90);
        QFile::remove(wav150);
    }
};

QTEST_MAIN(TestLibrary)
#include "tst_library.moc"
