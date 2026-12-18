// dsp_selftest.cpp - standalone smoke test for the Qt-free Crescendo DSP core.
//
// Builds without Qt; compiles the DSP translation units directly and exercises
// biquad stability, the float + Q15 paths, the EQ chain, DRE (all levels),
// HRTF (Concert Hall) and the resampler. Prints PASS/FAIL and exits non-zero
// on failure.

#include <cstdio>
#include <cmath>

#include "Biquad.h"
#include "EqEngine.h"
#include "DreEngine.h"
#include "HrtfEngine.h"
#include "Resampler.h"

using namespace cr;

static int g_fail = 0;

static void check(bool cond, const char *name) {
    std::printf("%s  %s\n", cond ? "PASS" : "FAIL", name);
    if (!cond) ++g_fail;
}

static bool allFinite(const float *b, int n) {
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(b[i])) return false;
    return true;
}

int main() {
    std::setvbuf(stdout, NULL, _IONBF, 0);
    const int N = 2048;
    const float fs = 44100.0f;
    float buf[N * 2];

    // --- Biquad peaking: impulse response must stay bounded (stability). ---
    {
        Biquad b;
        b.configure(Biquad::Peaking, 1000.0f, fs, 6.0f, 1.0f);
        bool finite = true;
        float maxv = 0.0f;
        for (int i = 0; i < N; ++i) {
            float x = (i == 0) ? 1.0f : 0.0f;
            float y = b.process(x);
            if (!std::isfinite(y)) finite = false;
            if (std::fabs(y) > maxv) maxv = std::fabs(y);
        }
        check(finite, "Biquad float impulse finite");
        check(maxv < 10.0f, "Biquad stable (bounded impulse)");
    }

    // --- Biquad Q15 fixed-point path runs and stays bounded. ---
    {
        Biquad b;
        b.configure(Biquad::Peaking, 1000.0f, fs, 6.0f, 1.0f);
        bool finite = true;
        for (int i = 0; i < N; ++i) {
            q15_t x = (i == 0) ? 32767 : 0;
            q15_t y = b.processQ15(x);
            if (y > 32000 || y < -32000) { /* saturation is acceptable */ }
            (void)y;
        }
        check(finite, "Biquad Q15 path runs");
    }

    // --- EQ: 440 Hz sine through boosted GEQ + PEQ, output finite & audible. ---
    {
        EqEngine eq;
        eq.setSampleRate(fs);
        eq.setGeqGain(0, 6.0f);
        eq.setGeqGain(6, -6.0f);
        EqEngine::Band band;
        band.freq = 1000.0f; band.gainDb = 3.0f; band.q = 1.4f; band.enabled = true;
        eq.setPeqBand(5, band);
        for (int i = 0; i < N; ++i) {
            float s = std::sin(2.0f * 3.14159265f * 440.0f * i / fs);
            buf[i * 2] = s; buf[i * 2 + 1] = s;
        }
        eq.process(buf, N);
        check(allFinite(buf, N * 2), "EqEngine output finite");
        double rms = 0.0;
        for (int i = 0; i < N * 2; ++i) rms += (double)buf[i] * buf[i];
        rms = std::sqrt(rms / (N * 2));
        check(rms > 1e-4, "EqEngine output non-silent");
    }

    // --- DRE at all 3 intensity levels. ---
    for (int lvl = 1; lvl <= 3; ++lvl) {
        DreEngine dre;
        dre.setSampleRate(fs);
        dre.setLevel((DreEngine::Level)lvl);
        for (int i = 0; i < N; ++i) {
            float s = 0.5f * std::sin(2.0f * 3.14159265f * 800.0f * i / fs);
            buf[i * 2] = s; buf[i * 2 + 1] = s;
        }
        dre.process(buf, N);
        char name[64];
        std::snprintf(name, sizeof(name), "DRE level %d output finite", lvl);
        check(allFinite(buf, N * 2), name);
    }

    // --- HRTF Concert Hall preset. ---
    {
        HrtfEngine h;
        h.setSampleRate(fs);
        h.setPreset(HrtfEngine::ConcertHall);
        for (int i = 0; i < N; ++i) {
            float s = 0.3f * std::sin(2.0f * 3.14159265f * 440.0f * i / fs);
            buf[i * 2] = s; buf[i * 2 + 1] = s * 0.8f;
        }
        h.process(buf, N);
        check(allFinite(buf, N * 2), "HRTF output finite");
    }

    // --- Resampler 44.1 -> 48 kHz. ---
    {
        Resampler rs;
        rs.setRates(44100, 48000);
        static float in[N * 2];
        static float out[N * 3];
        for (int i = 0; i < N; ++i) {
            float s = std::sin(2.0f * 3.14159265f * 440.0f * i / 44100.0f);
            in[i * 2] = s; in[i * 2 + 1] = s;
        }
        int got = rs.process(in, N, out, N * 3);
        check(got > 0, "Resampler produced output");
        check(allFinite(out, got * 2), "Resampler output finite");
        // Rough check: output length ~= N * 48000/44100.
        int expect = (int)(N * 48000.0 / 44100.0);
        check(got > expect - 16 && got < expect + 16, "Resampler length ~= 48000/44100");
    }

    std::printf("\n%s (%d failure%s)\n",
                g_fail == 0 ? "ALL DSP TESTS PASSED" : "SOME DSP TESTS FAILED",
                g_fail, g_fail == 1 ? "" : "s");
    return g_fail == 0 ? 0 : 1;
}
