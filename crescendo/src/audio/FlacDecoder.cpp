#include "audio/FlacDecoder.h"
#include "dsp/Fixed.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_SIMD
#define DR_FLAC_NO_OGG
#define DR_FLAC_BUFFER_SIZE 32768
#include "dr_flac.h"

namespace cr {

static size_t flacOnRead(void *userData, void *bufferOut, size_t bytesToRead) {
    FlacIoCtx *ctx = static_cast<FlacIoCtx*>(userData);
    qint64 n = ctx->file->read(static_cast<char*>(bufferOut), (qint64)bytesToRead);
    return n > 0 ? (size_t)n : 0;
}

static drflac_bool32 flacOnSeek(void *userData, int offset, drflac_seek_origin origin) {
    FlacIoCtx *ctx = static_cast<FlacIoCtx*>(userData);
    qint64 target = offset;
    if (origin == DRFLAC_SEEK_CUR) target = ctx->file->pos() + offset;
    else if (origin == DRFLAC_SEEK_END) target = ctx->file->size() + offset;
    if (target < 0 || target > ctx->file->size()) return DRFLAC_FALSE;
    return ctx->file->seek(target) ? DRFLAC_TRUE : DRFLAC_FALSE;
}

static drflac_bool32 flacOnTell(void *userData, drflac_int64 *pCursor) {
    FlacIoCtx *ctx = static_cast<FlacIoCtx*>(userData);
    if (!pCursor || !ctx || !ctx->file) return DRFLAC_FALSE;
    *pCursor = (drflac_int64)ctx->file->pos();
    return DRFLAC_TRUE;
}

static void flacOnMeta(void *userData, drflac_metadata *meta) {
    FlacIoCtx *ctx = static_cast<FlacIoCtx*>(userData);
    ReplayGainInfo *rg = ctx ? ctx->rg : 0;
    if (!rg || meta->type != DRFLAC_METADATA_BLOCK_TYPE_VORBIS_COMMENT) return;
    drflac_vorbis_comment_iterator it;
    drflac_init_vorbis_comment_iterator(&it, meta->data.vorbis_comment.commentCount,
                                       meta->data.vorbis_comment.pComments);
    drflac_uint32 len = 0;
    const char *p = 0;
    while ((p = drflac_next_vorbis_comment(&it, &len)) != NULL) {
        QByteArray entry(p, (int)len);
        int eq = entry.indexOf('=');
        if (eq <= 0) continue;
        QString key = QString::fromUtf8(entry.left(eq)).trimmed().toUpper();
        QString val = QString::fromUtf8(entry.mid(eq + 1)).trimmed();
        if (key == QLatin1String("REPLAYGAIN_TRACK_GAIN")) {
            val.remove(QLatin1String("dB"), Qt::CaseInsensitive);
            bool ok = false;
            float g = val.trimmed().toFloat(&ok);
            if (ok) { rg->trackGainDb = g; rg->hasTrack = true; }
        } else if (key == QLatin1String("REPLAYGAIN_TRACK_PEAK")) {
            bool ok = false;
            float pk = val.toFloat(&ok);
            if (ok && pk > 0.0f) rg->trackPeak = pk;
        } else if (key == QLatin1String("REPLAYGAIN_ALBUM_GAIN")) {
            val.remove(QLatin1String("dB"), Qt::CaseInsensitive);
            bool ok = false;
            float g = val.trimmed().toFloat(&ok);
            if (ok) { rg->albumGainDb = g; rg->hasAlbum = true; }
        } else if (key == QLatin1String("REPLAYGAIN_ALBUM_PEAK")) {
            bool ok = false;
            float pk = val.toFloat(&ok);
            if (ok && pk > 0.0f) rg->albumPeak = pk;
        }
    }
}

FlacDecoder::FlacDecoder() : flac_(0), framePos_(0) {
    ioCtx_.file = &file_;
    ioCtx_.rg = &rg_;
}

FlacDecoder::~FlacDecoder() { close(); }

bool FlacDecoder::open(const QString &path, QString *errOut) {
    close();
    file_.setFileName(path);
    if (!file_.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = QString::fromUtf8("无法打开 FLAC 文件");
        return false;
    }

    rg_ = ReplayGainInfo();
    ioCtx_.file = &file_;
    ioCtx_.rg = &rg_;
    drflac *df = drflac_open_with_metadata(flacOnRead, flacOnSeek, flacOnTell, flacOnMeta, &ioCtx_, NULL);
    if (!df) {
        if (errOut) *errOut = QString::fromUtf8("无法解析 FLAC 文件");
        file_.close();
        return false;
    }
    if (df->channels < 1 || df->channels > 2 || df->sampleRate == 0) {
        if (errOut) *errOut = QString::fromUtf8("不支持的 FLAC 声道或采样率");
        drflac_close(df);
        file_.close();
        return false;
    }

    flac_ = df;
    fmt_.sampleRate = (int)df->sampleRate;
    fmt_.channels = (int)df->channels;
    fmt_.bitsPerSample = (int)df->bitsPerSample;
    fmt_.totalFrames = (qint64)df->totalPCMFrameCount;
    fmt_.isVbr = true;
    fmt_.codecName = QLatin1String("FLAC");
    if (fmt_.totalFrames > 0 && fmt_.sampleRate > 0) {
        double sec = (double)fmt_.totalFrames / (double)fmt_.sampleRate;
        fmt_.bitrateKbps = (int)((double)file_.size() * 8.0 / sec / 1000.0 + 0.5);
    } else {
        fmt_.bitrateKbps = 0;
    }
    framePos_ = 0;
    return true;
}

void FlacDecoder::close() {
    if (flac_) {
        drflac_close(static_cast<drflac*>(flac_));
        flac_ = 0;
    }
    if (file_.isOpen()) file_.close();
    framePos_ = 0;
}

int FlacDecoder::read(qint32 *out24Stereo, int frames) {
    if (!flac_ || frames <= 0 || !out24Stereo) return 0;
    drflac *df = static_cast<drflac*>(flac_);
    int ch = df->channels;
    int n = 0;
    if (ch == 2) {
        drflac_uint64 got = drflac_read_pcm_frames_s32(df, (drflac_uint64)frames, out24Stereo);
        if (got == 0) return 0;
        n = (int)got;
        int total = n * 2;
        for (int i = 0; i < total; ++i) {
            out24Stereo[i] >>= 8;
        }
    } else {
        if (scratch_.size() < frames * ch) scratch_.resize(frames * ch);
        drflac_uint64 got = drflac_read_pcm_frames_s32(df, (drflac_uint64)frames, scratch_.data());
        if (got == 0) return 0;
        n = (int)got;
        const qint32 *src = scratch_.constData();
        for (int i = 0; i < n; ++i) {
            qint32 v = src[i] >> 8;
            out24Stereo[i * 2] = v;
            out24Stereo[i * 2 + 1] = v;
        }
    }
    framePos_ += n;
    return n;
}

bool FlacDecoder::seekToFrame(qint64 frame) {
    if (!flac_) return false;
    drflac *df = static_cast<drflac*>(flac_);
    if (frame < 0) frame = 0;
    if (fmt_.totalFrames >= 0 && frame > fmt_.totalFrames) frame = fmt_.totalFrames;
    if (!drflac_seek_to_pcm_frame(df, (drflac_uint64)frame)) return false;
    framePos_ = frame;
    return true;
}

} // namespace cr
