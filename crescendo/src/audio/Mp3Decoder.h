#ifndef CRESCENDO_AUDIO_MP3DECODER_H
#define CRESCENDO_AUDIO_MP3DECODER_H

#include "audio/Decoder.h"
#include "audio/LameTag.h"
#include <QFile>

namespace cr {

struct Mp3MadState;

class Mp3Decoder : public AudioDecoder {
public:
    Mp3Decoder();
    ~Mp3Decoder();

    bool open(const QString &path, QString *errOut = 0);
    void close();
    int read(qint32 *out24Stereo, int frames);
    bool seekToFrame(qint64 frame);
    qint64 framePosition() const { return framePos_; }
    const AudioFormat &format() const { return fmt_; }
    ReplayGainInfo replayGain() const { return info_.replayGain; }

private:
    bool decodeNextFrame(int prerollCount);
    void appendPcmFromSynth(int startSample, int endSample);

    QFile file_;
    Mp3StreamInfo info_;
    Mp3MadState *mad_;
    AudioFormat fmt_;

    int fifoLen_;
    int fifoHead_;
    qint64 framePos_;
    qint64 rawDecodedSamples_;
    qint64 rawTotalSamples_;
    int skipStartRemain_;
    bool eof_;
    bool guardAppended_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_MP3DECODER_H
