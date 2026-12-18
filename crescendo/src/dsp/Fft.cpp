#include "dsp/Fft.h"
#include <math.h>
#include <string.h>

namespace cr {

static bool g_tablesReady = false;
static qint16 g_hannQ15[FixedFft::N];
static qint16 g_cosQ15[FixedFft::N / 2];
static qint16 g_sinQ15[FixedFft::N / 2];
static quint8 g_bitRev[FixedFft::N];

static void initTables() {
    if (g_tablesReady) return;
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < FixedFft::N; ++i) {
        double w = 0.5 * (1.0 - cos(2.0 * pi * i / (FixedFft::N - 1)));
        g_hannQ15[i] = (qint16)(w * 32767.0);
        int rev = 0, x = i;
        for (int b = 0; b < 8; ++b) { rev = (rev << 1) | (x & 1); x >>= 1; }
        g_bitRev[i] = (quint8)rev;
    }
    for (int i = 0; i < FixedFft::N / 2; ++i) {
        double ang = -2.0 * pi * i / FixedFft::N;
        g_cosQ15[i] = (qint16)(cos(ang) * 32767.0);
        g_sinQ15[i] = (qint16)(sin(ang) * 32767.0);
    }
    g_tablesReady = true;
}

void FixedFft::computeBands(const qint16 *interleavedStereo, int frames, quint8 *outBands32) {
    initTables();
    memset(outBands32, 0, Bands);
    if (!interleavedStereo || frames <= 0) return;

    qint32 re[N];
    qint32 im[N];
    int n = frames < N ? frames : N;
    for (int i = 0; i < N; ++i) {
        int s = (i < n) ? (((int)interleavedStereo[i * 2] + (int)interleavedStereo[i * 2 + 1]) >> 1) : 0;
        int w = ((s * (int)g_hannQ15[i]) >> 15);
        re[g_bitRev[i]] = w;
        im[i] = 0;
    }

    for (int len = 2; len <= N; len <<= 1) {
        int half = len >> 1;
        int step = N / len;
        for (int i = 0; i < N; i += len) {
            int tw = 0;
            for (int j = 0; j < half; ++j) {
                qint32 c = g_cosQ15[tw];
                qint32 s = g_sinQ15[tw];
                tw += step;

                qint32 tr = (qint32)(((qint64)re[i + j + half] * c - (qint64)im[i + j + half] * s) >> 15);
                qint32 ti = (qint32)(((qint64)re[i + j + half] * s + (qint64)im[i + j + half] * c) >> 15);

                re[i + j + half] = (re[i + j] - tr) >> 1;
                im[i + j + half] = (im[i + j] - ti) >> 1;
                re[i + j] = (re[i + j] + tr) >> 1;
                im[i + j] = (im[i + j] + ti) >> 1;
            }
        }
    }

    // Group bins 1..127 quasi-logarithmically into 32 bands
    int binStart = 1;
    for (int b = 0; b < Bands; ++b) {
        int span = (b < 8) ? 1 : (b < 16 ? 2 : (b < 24 ? 4 : 8));
        int binEnd = binStart + span;
        if (binEnd > N / 2) binEnd = N / 2;
        qint32 maxMag = 0;
        for (int k = binStart; k < binEnd; ++k) {
            qint32 ar = re[k] < 0 ? -re[k] : re[k];
            qint32 ai = im[k] < 0 ? -im[k] : im[k];
            qint32 mag = (ar > ai) ? (ar + (ai >> 1)) : (ai + (ar >> 1));
            if (mag > maxMag) maxMag = mag;
        }
        binStart = binEnd;
        // Integer log-like scaling into 0..255 (replaces 24,576 libm log() calls/track on ARM11)
        int val = 0;
        if (maxMag > 0) {
            quint32 u = (quint32)maxMag + 1U;
            int msb = 0;
            quint32 t = u;
            if (t >= (1U << 16)) { msb += 16; t >>= 16; }
            if (t >= (1U << 8))  { msb += 8;  t >>= 8;  }
            if (t >= (1U << 4))  { msb += 4;  t >>= 4;  }
            if (t >= (1U << 2))  { msb += 2;  t >>= 2;  }
            if (t >= (1U << 1))  { msb += 1; }
            static const quint8 kFrac16[16] = {
                0, 2, 4, 5, 7, 9, 10, 11, 13, 14, 15, 17, 18, 19, 20, 21
            }; // round(32 * log(1 + f/16))
            int frac4 = (msb >= 4) ? (int)((u >> (msb - 4)) & 15U) : (int)((u << (4 - msb)) & 15U);
            int v = ((msb * 2269 + 50) / 100) + kFrac16[frac4]; // 32*ln(2) ~= 22.18
            val = qBound(0, v, 255);
        }
        outBands32[b] = (quint8)val;
    }
}

} // namespace cr
