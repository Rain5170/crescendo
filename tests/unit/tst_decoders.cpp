#include <QtTest/QtTest>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QVector>
#include <math.h>

#include "audio/WavDecoder.h"
#include "audio/FlacDecoder.h"
#include "audio/Mp3Decoder.h"
#include "audio/Resampler.h"

using namespace cr;

static QVector<qint32> ffmpegDecodeS32(const QString &path, int channels = 2) {
    QVector<qint32> out;
    QProcess proc;
    QStringList args;
    args << QLatin1String("-v") << QLatin1String("error")
         << QLatin1String("-i") << path
         << QLatin1String("-ac") << QString::number(channels)
         << QLatin1String("-f") << QLatin1String("s32le")
         << QLatin1String("-");
    proc.start(QLatin1String("D:/Tools/ffmpeg/bin/ffmpeg.exe"), args);
    if (!proc.waitForFinished(15000)) return out;
    QByteArray raw = proc.readAllStandardOutput();
    int n = raw.size() / 4;
    out.resize(n);
    const unsigned char *p = (const unsigned char*)raw.constData();
    for (int i = 0; i < n; ++i) {
        qint32 v = (qint32)((quint32)p[i*4] | ((quint32)p[i*4+1]<<8) |
                            ((quint32)p[i*4+2]<<16) | ((quint32)p[i*4+3]<<24));
        out[i] = v >> 8; // convert s32le to PCM24
    }
    return out;
}

static QVector<qint32> decodeAll(AudioDecoder &dec, const QString &path) {
    QVector<qint32> out;
    QString err;
    if (!dec.open(path, &err)) return out;
    qint32 buf[2048 * 2];
    for (;;) {
        int n = dec.read(buf, 2048);
        if (n <= 0) break;
        int old = out.size();
        out.resize(old + n * 2);
        for (int i = 0; i < n * 2; ++i) out[old + i] = buf[i];
    }
    dec.close();
    return out;
}

class TestDecoders : public QObject {
    Q_OBJECT
private slots:
    void testWavBitExact() {
        QString p16 = QLatin1String("E:/crescendo_testdata/decoders/wav_16_44k.wav");
        QString p24 = QLatin1String("E:/crescendo_testdata/decoders/wav_24_48k.wav");
        QVERIFY(QFile::exists(p16));

        WavDecoder d16;
        QVector<qint32> got16 = decodeAll(d16, p16);
        QVector<qint32> ref16 = ffmpegDecodeS32(p16);
        QCOMPARE(got16.size(), ref16.size());
        for (int i = 0; i < got16.size(); ++i) {
            QCOMPARE(got16[i], ref16[i]);
        }

        WavDecoder d24;
        QVector<qint32> got24 = decodeAll(d24, p24);
        QVector<qint32> ref24 = ffmpegDecodeS32(p24);
        QCOMPARE(got24.size(), ref24.size());
        for (int i = 0; i < got24.size(); ++i) {
            QCOMPARE(got24[i], ref24[i]);
        }
    }

    void testFlacBitExact() {
        QString p16 = QLatin1String("E:/crescendo_testdata/decoders/flac_16_44k.flac");
        QString p24 = QLatin1String("E:/crescendo_testdata/decoders/flac_24_96k.flac");

        FlacDecoder d16;
        QVector<qint32> got16 = decodeAll(d16, p16);
        QVector<qint32> ref16 = ffmpegDecodeS32(p16);
        QCOMPARE(got16.size(), ref16.size());
        for (int i = 0; i < got16.size(); ++i) {
            QCOMPARE(got16[i], ref16[i]);
        }

        FlacDecoder d24;
        QVector<qint32> got24 = decodeAll(d24, p24);
        QVector<qint32> ref24 = ffmpegDecodeS32(p24);
        QCOMPARE(got24.size(), ref24.size());
        for (int i = 0; i < got24.size(); ++i) {
            QCOMPARE(got24[i], ref24[i]);
        }
    }

    void testMp3SnrAndLameGapless() {
        QString pCbr = QLatin1String("E:/crescendo_testdata/decoders/mp3_cbr128.mp3");
        QString pVbr = QLatin1String("E:/crescendo_testdata/decoders/mp3_vbr_v2.mp3");
        QString pMono = QLatin1String("E:/crescendo_testdata/decoders/mp3_mono_22k.mp3");

        const char *files[3] = { "cbr", "vbr", "mono" };
        QString paths[3] = { pCbr, pVbr, pMono };
        int chs[3] = { 2, 2, 1 };

        for (int k = 0; k < 3; ++k) {
            Mp3Decoder dec;
            QVector<qint32> got = decodeAll(dec, paths[k]);
            QVector<qint32> ref = ffmpegDecodeS32(paths[k], chs[k]);
            QVERIFY2(!got.isEmpty(), files[k]);
            QVERIFY2(!ref.isEmpty(), files[k]);

            int refFrames = ref.size() / chs[k];
            // LAME-tagged MP3 frame count should match ffmpeg within +/- 1 MPEG frame (1152 samples)
            int diffFrames = qAbs((got.size() / 2) - refFrames);
            QVERIFY2(diffFrames <= 1152, files[k]);

            // Best cross-correlation lag within +/- 2048 samples and verify SNR >= 40 dB
            int n = qMin(got.size() / 2, refFrames);
            int skip = qMin(2048, n / 4);
            int bestLag = 0;
            double bestSnr = -100.0;
            for (int lag = -2048; lag <= 2048; ++lag) {
                double sigE = 0.0, errE = 0.0;
                for (int i = skip; i < n - skip; ++i) {
                    int j = i + lag;
                    if (j < 0 || j >= refFrames) continue;
                    double g = (double)got[i * 2];
                    double r = (double)ref[j * chs[k]];
                    sigE += r * r;
                    errE += (g - r) * (g - r);
                }
                if (errE > 0.0 && sigE > 0.0) {
                    double snr = 10.0 * log10(sigE / errE);
                    if (snr > bestSnr) { bestSnr = snr; bestLag = lag; }
                }
            }
            qDebug() << files[k] << "gotFrames=" << (got.size()/2) << "refFrames=" << refFrames
                     << "bestLag=" << bestLag << "bestSnr=" << bestSnr;
            QVERIFY2(bestSnr >= 40.0, qPrintable(QString::fromLatin1("%1 SNR=%2 lag=%3").arg(files[k]).arg(bestSnr).arg(bestLag)));
        }
    }

    void testCorruptFilesSafe() {
        QString dir = QLatin1String("E:/crescendo_testdata/corrupt/");
        QStringList bad;
        bad << QLatin1String("zero.mp3")
            << QLatin1String("truncated.mp3")
            << QLatin1String("garbage.mp3")
            << QLatin1String("garbage.flac")
            << QLatin1String("fake_wav.mp3");
        for (int i = 0; i < bad.size(); ++i) {
            QString path = dir + bad[i];
            QString err;
            if (path.endsWith(QLatin1String(".flac"))) {
                FlacDecoder fd;
                QVERIFY(!fd.open(path, &err));
            } else {
                Mp3Decoder md;
                QVERIFY(!md.open(path, &err));
            }
        }
    }

    void testSeekAndResampler() {
        FlacDecoder fd;
        QVERIFY(fd.open(QLatin1String("E:/crescendo_testdata/decoders/flac_16_44k.flac")));
        QVERIFY(fd.seekToFrame(44100));
        qint32 buf[1024 * 2];
        QCOMPARE(fd.read(buf, 1024), 1024);
        QCOMPARE(fd.framePosition(), (qint64)(44100 + 1024));
        fd.close();

        Mp3Decoder md;
        QVERIFY(md.open(QLatin1String("E:/crescendo_testdata/decoders/mp3_vbr_v2.mp3")));
        QVERIFY(md.seekToFrame(22050));
        QVERIFY(md.read(buf, 1024) > 0);
        md.close();

        Resampler rs;
        QVERIFY(rs.configure(48000, 44100, 4));
        qint32 in24[480 * 2];
        qint32 out24[512 * 2];
        for (int i = 0; i < 480; ++i) {
            double v = sin(2.0 * 3.1415926535 * 1000.0 * i / 48000.0) * 4000000.0;
            in24[i * 2] = (qint32)v;
            in24[i * 2 + 1] = (qint32)v;
        }
        int nOut1 = rs.process(in24, 480, out24, 512);
        int nOut2 = rs.process(in24, 480, out24, 512);
        int nTotal = nOut1 + nOut2;
        QVERIFY(nTotal >= 840 && nTotal <= 900);
    }
};

QTEST_MAIN(TestDecoders)
#include "tst_decoders.moc"
