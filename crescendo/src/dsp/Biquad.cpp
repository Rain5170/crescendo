#include "dsp/Biquad.h"
#include <math.h>

namespace cr {

static const double kPi = 3.14159265358979323846;
static const qint32 kQ27One = (1 << 27);
static const qint64 kQ27Round = (1LL << 26);
// +36 dB headroom above PCM24 full-scale (+/- 2^23)
static const qint64 kStateLimit = ((1LL << 29) - 1);

static inline qint32 toQ27(double v) {
    if (v > 15.999) v = 15.999;
    if (v < -15.999) v = -15.999;
    qint64 q = (v >= 0.0) ? (qint64)(v * (double)kQ27One + 0.5)
                          : (qint64)(v * (double)kQ27One - 0.5);
    return (qint32)q;
}

static inline qint32 clampState(qint64 y) {
    if (y > kStateLimit) return (qint32)kStateLimit;
    if (y < -kStateLimit) return (qint32)(-kStateLimit);
    return (qint32)y;
}

Biquad::Biquad() {
    setIdentity();
    reset();
}

void Biquad::reset() {
    lx1_ = lx2_ = ly1_ = ly2_ = 0;
    rx1_ = rx2_ = ry1_ = ry2_ = 0;
}

void Biquad::setIdentity() {
    identity_ = true;
    b0_ = kQ27One;
    b1_ = b2_ = a1_ = a2_ = na1_ = na2_ = 0;
    fb0_ = 1.0;
    fb1_ = fb2_ = fa1_ = fa2_ = 0.0;
}

void Biquad::setNormalizedCoeffs(double b0, double b1, double b2, double a1, double a2) {
    fb0_ = b0; fb1_ = b1; fb2_ = b2; fa1_ = a1; fa2_ = a2;
    b0_ = toQ27(b0);
    b1_ = toQ27(b1);
    b2_ = toQ27(b2);
    a1_ = toQ27(a1);
    a2_ = toQ27(a2);
    na1_ = -a1_;
    na2_ = -a2_;
    identity_ = false;
}

void Biquad::configure(Type type, double freqHz, double gainDb, double q, int sampleRate) {
    if (type == Identity || sampleRate <= 0) {
        setIdentity();
        return;
    }
    if ((type == Peaking || type == LowShelf || type == HighShelf) && fabs(gainDb) < 1e-4) {
        setIdentity();
        return;
    }

    double fs = (double)sampleRate;
    double nyq = fs * 0.495;
    if (freqHz < 10.0) freqHz = 10.0;
    if (freqHz > nyq) freqHz = nyq;
    if (q < 0.1) q = 0.1;
    if (q > 30.0) q = 30.0;

    double w0 = 2.0 * kPi * freqHz / fs;
    double cw = cos(w0);
    double sw = sin(w0);
    double alpha = sw / (2.0 * q);

    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a0 = 1.0, a1 = 0.0, a2 = 0.0;

    if (type == Peaking) {
        double A = pow(10.0, gainDb / 40.0);
        b0 = 1.0 + alpha * A;
        b1 = -2.0 * cw;
        b2 = 1.0 - alpha * A;
        a0 = 1.0 + alpha / A;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha / A;
    } else if (type == LowShelf) {
        double A = pow(10.0, gainDb / 40.0);
        double twoSqrtAAlpha = 2.0 * sqrt(A) * alpha;
        b0 = A * ((A + 1.0) - (A - 1.0) * cw + twoSqrtAAlpha);
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
        b2 = A * ((A + 1.0) - (A - 1.0) * cw - twoSqrtAAlpha);
        a0 = (A + 1.0) + (A - 1.0) * cw + twoSqrtAAlpha;
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
        a2 = (A + 1.0) + (A - 1.0) * cw - twoSqrtAAlpha;
    } else if (type == HighShelf) {
        double A = pow(10.0, gainDb / 40.0);
        double twoSqrtAAlpha = 2.0 * sqrt(A) * alpha;
        b0 = A * ((A + 1.0) + (A - 1.0) * cw + twoSqrtAAlpha);
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
        b2 = A * ((A + 1.0) + (A - 1.0) * cw - twoSqrtAAlpha);
        a0 = (A + 1.0) - (A - 1.0) * cw + twoSqrtAAlpha;
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
        a2 = (A + 1.0) - (A - 1.0) * cw - twoSqrtAAlpha;
    } else if (type == LowPass) {
        b0 = (1.0 - cw) * 0.5;
        b1 = 1.0 - cw;
        b2 = (1.0 - cw) * 0.5;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
    } else if (type == HighPass) {
        b0 = (1.0 + cw) * 0.5;
        b1 = -(1.0 + cw);
        b2 = (1.0 + cw) * 0.5;
        a0 = 1.0 + alpha;
        a1 = -2.0 * cw;
        a2 = 1.0 - alpha;
    }

    if (fabs(a0) < 1e-12) {
        setIdentity();
        return;
    }
    setNormalizedCoeffs(b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0);
}

void Biquad::magnitudeSq(double c1, double s1, double c2, double s2, double &num2, double &den2) const {
    if (identity_) {
        num2 = 1.0;
        den2 = 1.0;
        return;
    }
    double nr = fb0_ + fb1_ * c1 + fb2_ * c2;
    double ni = fb1_ * s1 + fb2_ * s2;
    double dr = 1.0 + fa1_ * c1 + fa2_ * c2;
    double di = fa1_ * s1 + fa2_ * s2;
    num2 = nr * nr + ni * ni;
    den2 = dr * dr + di * di;
}

double Biquad::magnitudeDb(double freqHz, int sampleRate) const {
    if (identity_ || sampleRate <= 0) return 0.0;
    double w = 2.0 * kPi * freqHz / (double)sampleRate;
    double c1 = cos(w), s1 = -sin(w);
    double c2 = 2.0 * c1 * c1 - 1.0, s2 = 2.0 * s1 * c1;
    double num2 = 1.0, den2 = 1.0;
    magnitudeSq(c1, s1, c2, s2, num2, den2);
    if (den2 < 1e-18 || num2 < 1e-18) return -120.0;
    return 10.0 * log10(num2 / den2);
}

qint32 Biquad::processLeft(qint32 x0) {
    if (identity_) return x0;
    qint64 acc = kQ27Round;
    acc += (qint64)b0_ * (qint64)x0;
    acc += (qint64)b1_ * (qint64)lx1_;
    acc += (qint64)b2_ * (qint64)lx2_;
    acc += (qint64)na1_ * (qint64)ly1_;
    acc += (qint64)na2_ * (qint64)ly2_;
    qint32 y0 = clampState(acc >> 27);
    lx2_ = lx1_; lx1_ = x0;
    ly2_ = ly1_; ly1_ = y0;
    return y0;
}

qint32 Biquad::processRight(qint32 x0) {
    if (identity_) return x0;
    qint64 acc = kQ27Round;
    acc += (qint64)b0_ * (qint64)x0;
    acc += (qint64)b1_ * (qint64)rx1_;
    acc += (qint64)b2_ * (qint64)rx2_;
    acc += (qint64)na1_ * (qint64)ry1_;
    acc += (qint64)na2_ * (qint64)ry2_;
    qint32 y0 = clampState(acc >> 27);
    rx2_ = rx1_; rx1_ = x0;
    ry2_ = ry1_; ry1_ = y0;
    return y0;
}

void Biquad::processStereo(qint32 *interleaved24, int frames) {
    if (identity_ || frames <= 0 || !interleaved24) return;
    const qint32 b0 = b0_, b1 = b1_, b2 = b2_, na1 = na1_, na2 = na2_;
    qint32 lx1 = lx1_, lx2 = lx2_, ly1 = ly1_, ly2 = ly2_;
    qint32 rx1 = rx1_, rx2 = rx2_, ry1 = ry1_, ry2 = ry2_;

    for (int i = 0; i < frames; ++i) {
        qint32 xl = interleaved24[i * 2];
        qint64 accL = kQ27Round;
        accL += (qint64)b0 * (qint64)xl;
        accL += (qint64)b1 * (qint64)lx1;
        accL += (qint64)b2 * (qint64)lx2;
        accL += (qint64)na1 * (qint64)ly1;
        accL += (qint64)na2 * (qint64)ly2;
        qint32 yl = clampState(accL >> 27);
        lx2 = lx1; lx1 = xl;
        ly2 = ly1; ly1 = yl;
        interleaved24[i * 2] = yl;

        qint32 xr = interleaved24[i * 2 + 1];
        qint64 accR = kQ27Round;
        accR += (qint64)b0 * (qint64)xr;
        accR += (qint64)b1 * (qint64)rx1;
        accR += (qint64)b2 * (qint64)rx2;
        accR += (qint64)na1 * (qint64)ry1;
        accR += (qint64)na2 * (qint64)ry2;
        qint32 yr = clampState(accR >> 27);
        rx2 = rx1; rx1 = xr;
        ry2 = ry1; ry1 = yr;
        interleaved24[i * 2 + 1] = yr;
    }

    lx1_ = lx1; lx2_ = lx2; ly1_ = ly1; ly2_ = ly2;
    rx1_ = rx1; rx2_ = rx2; ry1_ = ry1; ry2_ = ry2;
}

} // namespace cr
