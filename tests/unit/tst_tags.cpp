#include <QtTest/QtTest>
#include <QDir>
#include <QTextCodec>

#include "core/Paths.h"
#include "core/Settings.h"
#include "library/TagReader.h"
#include "library/Cue.h"
#include "library/Lrc.h"
#include "library/M3u.h"

using namespace cr;

class TestTags : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QTextCodec *utf8 = QTextCodec::codecForName("UTF-8");
        if (utf8) {
            QTextCodec::setCodecForCStrings(utf8);
            QTextCodec::setCodecForTr(utf8);
        }
        Paths::init(QDir::tempPath() + QLatin1String("/crescendo_test_tags"));
        Settings::instance().load();
        Settings::instance().tagEncoding = Settings::EncAuto;
    }

    void testId3GbkUtf8Utf16BigApic() {
        QString dir = QLatin1String("E:/crescendo_testdata/tags/");
        TrackInfo ti;
        QByteArray cov;

        QVERIFY(TagReader::readTrack(dir + QLatin1String("id3v1_gbk.mp3"), ti));
        QCOMPARE(ti.title, QString::fromUtf8("晴天"));
        QCOMPARE(ti.artist, QString::fromUtf8("周杰伦"));
        QCOMPARE(ti.album, QString::fromUtf8("叶惠美"));

        QVERIFY(TagReader::readTrack(dir + QLatin1String("id3v23_gbk_in_latin1.mp3"), ti));
        QCOMPARE(ti.title, QString::fromUtf8("浮夸"));
        QCOMPARE(ti.artist, QString::fromUtf8("陈奕迅"));
        QCOMPARE(ti.album, QString::fromUtf8("U87"));

        QVERIFY(TagReader::readTrack(dir + QLatin1String("id3v24_utf8.mp3"), ti));
        QCOMPARE(ti.title, QString::fromUtf8("夜曲"));
        QCOMPARE(ti.artist, QString::fromUtf8("周杰伦"));
        QVERIFY(ti.replayGain.hasTrack);
        QVERIFY(qAbs(ti.replayGain.trackGainDb - (-4.5f)) < 0.05f);

        cov.clear();
        QVERIFY(TagReader::readTrack(dir + QLatin1String("id3v23_utf16.mp3"), ti, &cov));
        QCOMPARE(ti.title, QString::fromUtf8("红豆"));
        QCOMPARE(ti.artist, QString::fromUtf8("王菲"));
        QVERIFY(!cov.isEmpty());

        cov.clear();
        QVERIFY(TagReader::readTrack(dir + QLatin1String("id3_big_apic.mp3"), ti, &cov));
        QCOMPARE(ti.title, QLatin1String("Big Cover Track"));
        QVERIFY(cov.size() > 1024 * 1024);
    }

    void testFlacMp4ApeAndFilename() {
        QString dir = QLatin1String("E:/crescendo_testdata/tags/");
        TrackInfo ti;
        QByteArray cov;

        QVERIFY(TagReader::readTrack(dir + QLatin1String("flac_vc_cover.flac"), ti, &cov));
        QCOMPARE(ti.title, QString::fromUtf8("富士山下"));
        QCOMPARE(ti.artist, QString::fromUtf8("陈奕迅"));
        QVERIFY(!cov.isEmpty());
        QVERIFY(ti.replayGain.hasTrack);
        QVERIFY(qAbs(ti.replayGain.trackGainDb - (-3.2f)) < 0.05f);

        cov.clear();
        QVERIFY(TagReader::readTrack(dir + QLatin1String("m4a_tags.m4a"), ti, &cov));
        QCOMPARE(ti.title, QString::fromUtf8("七里香"));
        QCOMPARE(ti.artist, QString::fromUtf8("周杰伦"));
        QVERIFY(!cov.isEmpty());

        QVERIFY(TagReader::readTrack(dir + QLatin1String("ape_tag.mp3"), ti));
        QCOMPARE(ti.title, QString::fromUtf8("APE 标题"));
        QCOMPARE(ti.artist, QString::fromUtf8("APE 歌手"));

        QVERIFY(TagReader::readTrack(dir + QString::fromUtf8("陈奕迅 - 十年.mp3"), ti));
        QCOMPARE(ti.artist, QString::fromUtf8("陈奕迅"));
        QCOMPARE(ti.title, QString::fromUtf8("十年"));
    }

    void testCueLrcM3u() {
        QVector<TrackInfo> cue = CueParser::parseFile(
            QLatin1String("E:/crescendo_testdata/lib1000/CUE_Album/album_cue.cue"), 6000);
        QCOMPARE(cue.size(), 3);
        QCOMPARE(cue[0].title, QString::fromUtf8("乐章一"));
        QCOMPARE(cue[0].cueStartMs, (qint64)0);
        QCOMPARE(cue[0].cueEndMs, (qint64)2000);
        QCOMPARE(cue[2].cueStartMs, (qint64)4000);
        QCOMPARE(cue[2].cueEndMs, (qint64)6000);

        QVector<LrcLine> l1 = LrcParser::parseFile(QLatin1String("E:/crescendo_testdata/tags/id3v24_utf8.lrc"));
        QCOMPARE(l1.size(), 3);
        QCOMPARE(l1[0].text, QString::fromUtf8("测试歌词第一行"));
        QCOMPARE(LrcParser::activeLineIndex(l1, 1100), 1);

        QVector<LrcLine> l2 = LrcParser::parseFile(QLatin1String("E:/crescendo_testdata/tags/id3v1_gbk.lrc"));
        QCOMPARE(l2.size(), 3);
        QCOMPARE(l2[1].text, QString::fromUtf8("测试歌词第二行"));

        QStringList pl = M3uCodec::importFile(QLatin1String("E:/crescendo_testdata/lib1000/test_list.m3u8"));
        QCOMPARE(pl.size(), 2);
        QVERIFY(pl[0].endsWith(QLatin1String("gapless_01.flac")));
    }
};

QTEST_MAIN(TestTags)
#include "tst_tags.moc"
