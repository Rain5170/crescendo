#ifndef CRESCENDO_AUDIO_WAVDECODER_H
#define CRESCENDO_AUDIO_WAVDECODER_H

#include "audio/Decoder.h"
#include <QFile>

namespace cr {

class WavDecoder : public AudioDecoder {
public:
    WavDecoder();
    ~WavDecoder();

    bool open(const QString &path, QString *errOut = 0);
    void close();
    int read(qint32 *out24Stereo, int frames);
    bool seekToFrame(qint64 frame);
    qint64 framePosition() const { return framePos_; }
    const AudioFormat &format() const { return fmt_; }

private:
    QFile file_;
    AudioFormat fmt_;
    qint64 dataOffset_;
    qint64 dataSize_;
    qint64 framePos_;
    int blockAlign_;
    bool isFloat_;
    QByteArray ioBuf_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_WAVDECODER_H
