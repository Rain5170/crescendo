#include <QtTest/QtTest>
#include <QDir>
#include <QVector>
#include <math.h>

#include "core/Log.h"
#include "core/Paths.h"
#include "core/Settings.h"
#include "dsp/Biquad.h"
#include "dsp/GraphicEq.h"
#include "dsp/ParametricEq.h"
#include "dsp/Calibration.h"
#include "dsp/Dre.h"
#include "dsp/Hrtf.h"
#include "dsp/Presets.h"
#include "dsp/DspChain.h"
#include "analysis/Mood.h"

using namespace cr;

static const double kTwoPi = 6.28318530717958647692;

static double measureBiquadGainDb(Biquad &bq, double freqHz, int sr) {
    bq.reset();
    const int settle = 8192;
    const int meas = 8192;
    const double amp = 1048576.0; // ~2^20 PCM24 headroom
    double phase = 0.0;
    double step = kTwoPi * freqHz / (double)sr;

    QVector<qint32> buf((settle + meas) * 2);
    for (int i = 0; i < settle + meas; ++i) {
        qint32 s = qRound(amp * sin(phase));
        buf[i * 2] = s;
        buf[i * 2 + 1] = s;
        phase += step;
        if (phase >= kTwoPi) phase -= kTwoPi;
    }

    bq.processStereo(buf.data(), settle + meas);

    double sumIn2 = 0.0, sumOut2 = 0.0;
    for (int i = settle; i < settle + meas; ++i) {
        double y = (double)buf[i * 2];
        sumOut2 += y * y;
        sumIn2 += amp * amp * 0.5;
    }
    if (sumOut2 < 1e-12) return -120.0;
    double rmsOut = sqrt(sumOut2 / (double)meas);
    double rmsIn = amp / sqrt(2.0);
    return 20.0 * log10(rmsOut / rmsIn);
}

class TestDsp : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        Paths::init(QDir::tempPath() + QLatin1String("/crescendo_test_dsp"));
        Log::init(Paths::logsDir());
    }

    void cleanupTestCase() {
        Log::shutdown();
    }

    void testBiquad30PointResponse() {
        const int sr = 44100;
        struct Case { Biquad::Type type; double fc; double g; double q; };
        Case cases[4] = {
            { Biquad::Peaking,   1000.0,  6.0, 1.4 },
            { Biquad::Peaking,    250.0, -6.0, 1.2 },
            { Biquad::LowShelf,   120.0,  6.0, 0.707 },
            { Biquad::HighShelf, 8000.0, -6.0, 0.707 }
        };

        for (int c = 0; c < 4; ++c) {
            Biquad bq;
            bq.configure(cases[c].type, cases[c].fc, cases[c].g, cases[c].q, sr);
            double maxErr = 0.0;
            for (int p = 0; p < 30; ++p) {
                double f = 31.5 * pow(16000.0 / 31.5, (double)p / 29.0);
                double expected = bq.magnitudeDb(f, sr);
                double measured = measureBiquadGainDb(bq, f, sr);
                double err = fabs(measured - expected);
                if (err > maxErr) maxErr = err;
                QVERIFY2(err <= 0.5, qPrintable(QString::fromLatin1("Case %1 f=%2Hz exp=%3 meas=%4 err=%5")
                    .arg(c).arg(f, 0, 'f', 1).arg(expected, 0, 'f', 3).arg(measured, 0, 'f', 3).arg(err, 0, 'f', 3)));
            }
            qDebug("Biquad case %d maxErr=%.4f dB", c, maxErr);
        }
    }

    void testBitExactBypass() {
        DspChain chain;
        chain.setSampleRate(44100);

        const int frames = 1024;
        QVector<qint32> pcm24(frames * 2);
        QVector<qint16> orig16(frames * 2);
        QVector<qint16> out16(frames * 2);
        for (int i = 0; i < frames * 2; ++i) {
            qint16 s = (qint16)(((i * 7919) % 65535) - 32767);
            orig16[i] = s;
            pcm24[i] = (qint32)s << 8;
        }

        // 1. Master off
        chain.setMasterEnabled(false);
        QVERIFY(chain.isBitExactBypass());
        QVector<qint32> work = pcm24;
        chain.processToInt16(work.data(), frames, out16.data());
        for (int i = 0; i < frames * 2; ++i) {
            QCOMPARE(out16[i], orig16[i]);
        }

        // 2. Master on, all neutral
        chain.setMasterEnabled(true);
        QVERIFY(chain.isBitExactBypass());
        work = pcm24;
        chain.processToInt16(work.data(), frames, out16.data());
        for (int i = 0; i < frames * 2; ++i) {
            QCOMPARE(out16[i], orig16[i]);
        }
    }

    void testExtremeStressNoWrap() {
        DspChain chain;
        chain.setSampleRate(44100);
        chain.setMasterEnabled(true);
        chain.setEqMode(0);
        int maxGeq[7] = { 12, 12, 12, 12, 12, 12, 12 };
        chain.graphicEq().setAllGains(maxGeq);
        chain.dre().setLevel(3);
        chain.hrtf().configure(3, 95, 75, 80); // Hall

        const int frames = 4096;
        QVector<qint32> in24(frames * 2);
        QVector<qint16> out16(frames * 2);
        // Full-scale sine + impulse + deterministic pseudo-noise
        for (int i = 0; i < frames; ++i) {
            qint32 s = (qint32)qRound((double)kPcm24Max * 0.99 * sin(kTwoPi * 440.0 * i / 44100.0));
            if (i == 50) s = kPcm24Max;
            if (i > 1000 && i < 2000) s = (((i * 2654435761U) & 0xFFFFFF) - 8388608);
            in24[i * 2] = s;
            in24[i * 2 + 1] = -s;
        }

        chain.processToInt16(in24.data(), frames, out16.data());
        qint64 energy = 0;
        for (int i = 0; i < frames * 2; ++i) {
            QVERIFY(out16[i] >= -32768 && out16[i] <= 32767);
            energy += qAbs((int)out16[i]);
        }
        QVERIFY(energy > 1000000LL);
    }

    void testCalibrationParser() {
        QString sampleDir = QLatin1String("D:/Antigravity-Workspace/Crescendo-Symbian/source/tools/calib_convert/samples");
        Calibration cal;
        QString err;

        // 1. Real AutoEq ParametricEQ.txt
        QVERIFY(cal.loadFile(sampleDir + QLatin1String("/Sennheiser_HD_600_ParametricEQ.txt"), &err));
        QCOMPARE(cal.bandCount(), 10);
        QCOMPARE(cal.warningsCount(), 0);
        QVERIFY(fabs(cal.preampDb() - (-6.1)) < 0.01);
        QVERIFY(fabs(cal.magnitudeDb(100.0)) > 0.2);

        // 2. Real Crescendo .ceq
        QVERIFY(cal.loadFile(sampleDir + QLatin1String("/Sennheiser_HD_600_ParametricEQ.ceq"), &err));
        QCOMPARE(cal.bandCount(), 10);
        QCOMPARE(cal.name(), QLatin1String("Sennheiser HD 600 (AutoEq Rtings B&K 5128)"));

        // 3. > 10 filters truncation (keeps top 10 by |gain|)
        QString many;
        many += QLatin1String("Preamp: -3.0 dB\n");
        for (int i = 1; i <= 14; ++i) {
            double gain = (i <= 4) ? 0.1 * i : (double)(i - 3);
            many += QString::fromLatin1("Filter %1: ON PK Fc %2 Hz Gain %3 dB Q 1.5\n").arg(i).arg(100 * i).arg(gain, 0, 'f', 1);
        }
        QVERIFY(cal.loadText(many, QLatin1String("Many"), &err));
        QCOMPARE(cal.bandCount(), 10);
        QCOMPARE(cal.truncatedFrom(), 14);
        QVERIFY(cal.warningsCount() >= 1);

        // 4. Out-of-range clamp + OFF skip
        QString clampTxt =
            QLatin1String("Preamp: -40.0 dB\n"
                          "Filter 1: OFF PK Fc 500 Hz Gain 5.0 dB Q 1.0\n"
                          "Filter 2: ON PK Fc 5 Hz Gain 25.0 dB Q 0.01\n");
        QVERIFY(cal.loadText(clampTxt, QLatin1String("Clamp"), &err));
        QCOMPARE(cal.bandCount(), 1);
        QVERIFY(cal.warningsCount() >= 4);
        QVERIFY(fabs(cal.preampDb() - (-20.0)) < 0.01);

        // 5. Missing field rejection
        QString badTxt = QLatin1String("Filter 1: ON PK Fc 1000 Hz Q 1.5\n");
        QVERIFY(!cal.loadText(badTxt, QLatin1String("Bad"), &err));
        QVERIFY(!err.isEmpty());
    }

    void testDreAndHrtfActive() {
        const int frames = 1024;
        QVector<qint32> src(frames * 2);
        for (int i = 0; i < frames; ++i) {
            src[i * 2] = qRound(4000000.0 * sin(kTwoPi * 4000.0 * i / 44100.0));
            src[i * 2 + 1] = 0; // mono left-only to verify HRTF crossfeed to right!
        }

        Dre dre;
        dre.setSampleRate(44100);
        dre.setLevel(2);
        QVector<qint32> dWork = src;
        dre.process(dWork.data(), frames);
        QVERIFY(dWork[500 * 2] != src[500 * 2]);

        Hrtf hrtf;
        hrtf.setSampleRate(44100);
        hrtf.configure(2, 68, 45, 30); // Room
        QVector<qint32> hWork = src;
        hrtf.process(hWork.data(), frames);
        qint64 rightEnergy = 0;
        for (int i = 100; i < frames; ++i) rightEnergy += qAbs(hWork[i * 2 + 1]);
        QVERIFY2(rightEnergy > 100000LL, "HRTF crossfeed must produce nonzero signal on opposite ear");
    }

    void testSmartEqAndSync() {
        Paths::init(QDir::tempPath() + QLatin1String("/crescendo_test_dsp_mood"));
        MoodStore::instance().clear();

        Settings &st = Settings::instance();
        bool savedMaster = st.dspMaster;
        bool savedAutoEq = st.analysisAutoEq;
        int savedEqMode = st.eqMode;
        int savedPrevMode = st.prevManualEqMode;

        st.eqMode = 1; // PEQ10 manual
        st.analysisAutoEq = false;
        st.prevManualEqMode = 1;
        st.setAutoEqEnabled(true);
        QCOMPARE(st.eqMode, 2);
        QVERIFY(st.analysisAutoEq);
        QCOMPARE(st.prevManualEqMode, 1);

        st.setAutoEqEnabled(false);
        QCOMPARE(st.eqMode, 1);
        QVERIFY(!st.analysisAutoEq);

        MoodPoint pt;
        pt.path = QLatin1String("E:/test_smart_energetic.wav");
        pt.size = 1234;
        pt.mtime = 5678;
        pt.valence = 820;
        pt.arousal = 860;
        pt.channel = Mood::Energetic;
        QVERIFY(MoodStore::instance().appendTo(pt));

        DspChain dsp;
        dsp.setSampleRate(44100);
        st.dspMaster = true;
        st.setAutoEqEnabled(true);
        dsp.syncFromSettings();
        dsp.applyMoodEqForPath(pt.path);

        QVERIFY(dsp.smartActive());
        QCOMPARE(dsp.smartChannel(), (int)Mood::Energetic);
        int expectedGains[7];
        Mood::eqPreset(Mood::Energetic, expectedGains);
        for (int i = 0; i < 7; ++i) {
            QCOMPARE(dsp.smartGain(i), expectedGains[i]);
        }

        // Unanalyzed fallback -> flat 0 dB
        dsp.applyMoodEqForPath(QLatin1String("E:/test_smart_unknown.wav"));
        QVERIFY(!dsp.smartActive());
        for (int i = 0; i < 7; ++i) {
            QCOMPARE(dsp.smartGain(i), 0);
        }

        // Switch back to PEQ10 -> Smart EQ disabled, PEQ preserved
        st.setAutoEqEnabled(false);
        dsp.syncFromSettings();
        dsp.applyMoodEqForPath(pt.path);
        QVERIFY(!dsp.smartActive());
        QCOMPARE(dsp.eqMode(), 1);

        st.dspMaster = savedMaster;
        st.analysisAutoEq = savedAutoEq;
        st.eqMode = savedEqMode;
        st.prevManualEqMode = savedPrevMode;
        MoodStore::instance().clear();
    }
};

QTEST_MAIN(TestDsp)
#include "tst_dsp.moc"
