#ifndef CRESCENDO_AUDIO_RESAMPLER_H
#define CRESCENDO_AUDIO_RESAMPLER_H

#include <QtGlobal>
#include <QVector>

namespace cr {

class Resampler {
public:
    Resampler();
    ~Resampler();

    bool configure(int srcRate, int dstRate, int quality = 4);
    void reset();

    int srcRate() const { return srcRate_; }
    int dstRate() const { return dstRate_; }
    bool isBypass() const { return srcRate_ == dstRate_; }

    // Resample interleaved stereo PCM24 from srcRate to dstRate.
    // Returns number of output frames written to out24.
    int process(const qint32 *in24, int inFrames, qint32 *out24, int maxOutFrames);

private:
    void *state_;
    int srcRate_;
    int dstRate_;
    QVector<qint16> in16_;
    QVector<qint16> out16_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_RESAMPLER_H
