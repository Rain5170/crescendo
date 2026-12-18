#ifndef CRESCENDO_AUDIO_LAMETAG_H
#define CRESCENDO_AUDIO_LAMETAG_H

#include <QtGlobal>
#include <QFile>
#include "dsp/ReplayGain.h"

namespace cr {

struct Mp3StreamInfo {
    qint64 audioStart;
    qint64 audioEnd;
    int sampleRate;
    int channels;
    int samplesPerFrame;
    int bitrateKbps;
    bool isVbr;
    bool hasXing;
    bool hasLame;
    quint32 totalMpegFrames;
    quint32 totalBytes;
    int encoderDelay;
    int encoderPadding;
    bool hasToc;
    quint8 toc[100];
    ReplayGainInfo replayGain;

    Mp3StreamInfo()
        : audioStart(0), audioEnd(0), sampleRate(44100), channels(2),
          samplesPerFrame(1152), bitrateKbps(0), isVbr(false),
          hasXing(false), hasLame(false), totalMpegFrames(0), totalBytes(0),
          encoderDelay(0), encoderPadding(0), hasToc(false) {
        for (int i = 0; i < 100; ++i) toc[i] = 0;
    }

    // Total decoded PCM frames after LAME gapless trimming (-1 if unknown).
    qint64 totalPcmFrames() const;
    int startTrimSamples() const;
};

bool probeMp3Stream(QFile &file, Mp3StreamInfo &info);

} // namespace cr

#endif // CRESCENDO_AUDIO_LAMETAG_H
