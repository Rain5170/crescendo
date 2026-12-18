#ifndef CRESCENDO_AUDIO_DECODER_H
#define CRESCENDO_AUDIO_DECODER_H

#include <QString>
#include <QtGlobal>
#include "dsp/ReplayGain.h"

namespace cr {

struct AudioFormat {
    int sampleRate;
    int channels;
    int bitsPerSample;
    int bitrateKbps;
    bool isVbr;
    qint64 totalFrames; // at source sampleRate, -1 if unknown
    QString codecName;

    AudioFormat()
        : sampleRate(44100), channels(2), bitsPerSample(16),
          bitrateKbps(0), isVbr(false), totalFrames(-1) {}
};

class AudioDecoder {
public:
    virtual ~AudioDecoder() {}

    virtual bool open(const QString &path, QString *errOut = 0) = 0;
    virtual void close() = 0;

    // Decode up to `frames` stereo interleaved PCM24 frames into `out24`.
    // Mono sources are duplicated into both L and R channels.
    // Returns frames decoded (0 on EOF or error).
    virtual int read(qint32 *out24Stereo, int frames) = 0;

    virtual bool seekToFrame(qint64 frame) = 0;
    virtual qint64 framePosition() const = 0;
    virtual const AudioFormat &format() const = 0;
    virtual ReplayGainInfo replayGain() const { return ReplayGainInfo(); }
};

} // namespace cr

#endif // CRESCENDO_AUDIO_DECODER_H
