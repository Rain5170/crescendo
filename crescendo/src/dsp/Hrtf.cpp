#include "dsp/Hrtf.h"
#include <string.h>

namespace cr {

Hrtf::Hrtf()
    : sampleRate_(44100),
      preset_(0),
      widthPct_(50),
      azimuthDeg_(35),
      reverbPct_(25),
      itdDelaySamples_(10),
      lpAlphaQ15_(7500),
      crossGainQ15_(6554),
      sideGainQ15_(32768),
      reverbGainQ15_(0),
      reflTap1_(480),
      reflTap2_(1020),
      itdWrite_(0),
      lpStateL_(0),
      lpStateR_(0),
      reflWrite_(0) {
    reset();
    rebuild();
}

void Hrtf::setSampleRate(int hz) {
    int sr = hz > 0 ? hz : 44100;
    if (sr != sampleRate_) {
        sampleRate_ = sr;
        rebuild();
    }
}

void Hrtf::reset() {
    memset(itdL_, 0, sizeof(itdL_));
    memset(itdR_, 0, sizeof(itdR_));
    memset(reflL_, 0, sizeof(reflL_));
    memset(reflR_, 0, sizeof(reflR_));
    itdWrite_ = 0;
    lpStateL_ = lpStateR_ = 0;
    reflWrite_ = 0;
}

void Hrtf::configure(int preset, int widthPct, int azimuthDeg, int reverbPct) {
    preset_ = qBound(0, preset, 4);
    widthPct_ = qBound(0, widthPct, 150);
    azimuthDeg_ = qBound(-90, azimuthDeg, 90);
    reverbPct_ = qBound(0, reverbPct, 100);
    rebuild();
}

void Hrtf::rebuild() {
    if (preset_ == 0) {
        crossGainQ15_ = 0;
        reverbGainQ15_ = 0;
        sideGainQ15_ = 32768;
        return;
    }

    int w = widthPct_, az = azimuthDeg_, rev = reverbPct_;
    if (preset_ == 1)      { w = 55; az = 25; rev = 10; } // Near
    else if (preset_ == 2) { w = 68; az = 40; rev = 26; } // Room
    else if (preset_ == 3) { w = 84; az = 60; rev = 48; } // Hall

    int absAz = (az < 0) ? -az : az;
    // ITD proportional to sin(|azimuth|) ~ 0.00ms..0.68ms
    double itdSec = 0.00068 * sin((double)absAz * 3.14159265 / 180.0);
    itdDelaySamples_ = qBound(3, qRound(itdSec * (double)sampleRate_), (int)ItdRingSize - 2);

    // 1-pole head shadow LP (~1.8 kHz)
    double wlp = 2.0 * 3.14159265 * 1800.0 / (double)sampleRate_;
    double alpha = wlp / (1.0 + wlp);
    lpAlphaQ15_ = qBound(512, qRound(alpha * 32768.0), 30000);

    // Crossfeed level (~0.17..0.27) and width factor (0.5..2.0 mapped from 0..150)
    crossGainQ15_ = 5500 + absAz * 38;
    sideGainQ15_ = 16384 + (w * 32768) / 100; // 0.5x .. 2.0x

    // Early reflection delay taps (11 ms and 23 ms)
    reflTap1_ = qBound(32, (sampleRate_ * 11) / 1000, (int)ReflRingSize - 2);
    reflTap2_ = qBound(64, (sampleRate_ * 23) / 1000, (int)ReflRingSize - 2);
    reverbGainQ15_ = (rev * 5243) / 100; // up to ~0.16 per tap
}

void Hrtf::process(qint32 *interleaved24, int frames) {
    if (preset_ == 0 || frames <= 0 || !interleaved24) return;

    const int delay = itdDelaySamples_;
    const qint32 alp = lpAlphaQ15_;
    const qint32 xGain = crossGainQ15_;
    const qint32 sGain = sideGainQ15_;
    const qint32 rGain = reverbGainQ15_;
    const int t1 = reflTap1_;
    const int t2 = reflTap2_;

    for (int i = 0; i < frames; ++i) {
        qint32 inL = interleaved24[i * 2];
        qint32 inR = interleaved24[i * 2 + 1];

        // M/S width shaping
        qint32 mid = (inL + inR) >> 1;
        qint32 side = (inL - inR) >> 1;
        side = (qint32)(((qint64)side * (qint64)sGain) >> 15);
        qint32 wL = mid + side;
        qint32 wR = mid - side;

        // ITD ring buffer write + delayed opposite ear read
        itdL_[itdWrite_] = wL;
        itdR_[itdWrite_] = wR;
        int readIdx = (itdWrite_ - delay) & ItdMask;
        qint32 delR = itdR_[readIdx];
        qint32 delL = itdL_[readIdx];
        itdWrite_ = (itdWrite_ + 1) & ItdMask;

        // Head-shadow 1-pole low-pass on crossfed signal
        lpStateR_ += (qint32)(((qint64)(delR - lpStateR_) * (qint64)alp) >> 15);
        lpStateL_ += (qint32)(((qint64)(delL - lpStateL_) * (qint64)alp) >> 15);

        qint32 outL = wL + (qint32)(((qint64)lpStateR_ * (qint64)xGain) >> 15);
        qint32 outR = wR + (qint32)(((qint64)lpStateL_ * (qint64)xGain) >> 15);

        // Early reflections (Room/Hall/Custom)
        if (rGain > 0) {
            reflL_[reflWrite_] = outL;
            reflR_[reflWrite_] = outR;
            int i1 = (reflWrite_ - t1) & ReflMask;
            int i2 = (reflWrite_ - t2) & ReflMask;
            qint32 reflLAdd = (qint32)(((qint64)(reflR_[i1] + (reflL_[i2] >> 1)) * (qint64)rGain) >> 15);
            qint32 reflRAdd = (qint32)(((qint64)(reflL_[i1] + (reflR_[i2] >> 1)) * (qint64)rGain) >> 15);
            outL += reflLAdd;
            outR += reflRAdd;
            reflWrite_ = (reflWrite_ + 1) & ReflMask;
        }

        interleaved24[i * 2]     = outL;
        interleaved24[i * 2 + 1] = outR;
    }
}

} // namespace cr
