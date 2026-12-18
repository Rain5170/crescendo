#ifndef CRESCENDO_DSP_REPLAYGAIN_H
#define CRESCENDO_DSP_REPLAYGAIN_H

#include "dsp/Fixed.h"
#include "core/Settings.h"

namespace cr {

struct ReplayGainInfo {
    float trackGainDb;
    float trackPeak;
    float albumGainDb;
    float albumPeak;
    bool hasTrack;
    bool hasAlbum;

    ReplayGainInfo()
        : trackGainDb(0.0f), trackPeak(1.0f),
          albumGainDb(0.0f), albumPeak(1.0f),
          hasTrack(false), hasAlbum(false) {}
};

class ReplayGain {
public:
    ReplayGain();

    void configure(Settings::ReplayGainMode mode, const ReplayGainInfo &info);
    qint32 gainQ15() const { return gainQ15_; }
    bool isUnity() const { return gainQ15_ == 32768; }

    void process(qint32 *interleaved24, int frames);

private:
    qint32 gainQ15_;
};

} // namespace cr

#endif // CRESCENDO_DSP_REPLAYGAIN_H
