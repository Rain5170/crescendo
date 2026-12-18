#ifndef CRESCENDO_AUDIO_FLACDECODER_H
#define CRESCENDO_AUDIO_FLACDECODER_H

#include "audio/Decoder.h"
#include <QFile>
#include <QVector>

namespace cr {

struct FlacIoCtx {
    QFile *file;
    ReplayGainInfo *rg;
};

class FlacDecoder : public AudioDecoder {
public:
    FlacDecoder();
    ~FlacDecoder();

    bool open(const QString &path, QString *errOut = 0);
    void close();
    int read(qint32 *out24Stereo, int frames);
    bool seekToFrame(qint64 frame);
    qint64 framePosition() const { return framePos_; }
    const AudioFormat &format() const { return fmt_; }
    ReplayGainInfo replayGain() const { return rg_; }

private:
    QFile file_;
    FlacIoCtx ioCtx_;
    void *flac_; // drflac*
    AudioFormat fmt_;
    ReplayGainInfo rg_;
    qint64 framePos_;
    QVector<qint32> scratch_;
};

} // namespace cr

#endif // CRESCENDO_AUDIO_FLACDECODER_H
