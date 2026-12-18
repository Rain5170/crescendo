#include "audio/Mp3Decoder.h"
#include "dsp/Fixed.h"
#include "mad.h"
#include <string.h>

namespace cr {

struct Mp3MadState {
    struct mad_stream stream;
    struct mad_frame frame;
    struct mad_synth synth;
    unsigned char inBuf[16384];
    qint32 pcmFrame[1152 * 2];
};

static inline qint32 madToPcm24(mad_fixed_t sample) {
    // MAD_F_FRACBITS is 28 -> PCM24 is 23 fractional bits -> pure 32-bit shift right 5.
    if (sample >= (MAD_F_ONE - 16)) return kPcm24Max;
    if (sample <= -MAD_F_ONE)       return kPcm24Min;
    return (qint32)((sample + 16) >> 5);
}

Mp3Decoder::Mp3Decoder()
    : mad_(0), fifoLen_(0), fifoHead_(0), framePos_(0), rawDecodedSamples_(0),
      rawTotalSamples_(-1), skipStartRemain_(0), eof_(false), guardAppended_(false) {
}

Mp3Decoder::~Mp3Decoder() {
    close();
}

bool Mp3Decoder::open(const QString &path, QString *errOut) {
    close();
    file_.setFileName(path);
    if (!file_.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = QString::fromUtf8("无法打开 MP3 文件");
        return false;
    }

    if (!probeMp3Stream(file_, info_)) {
        if (errOut) *errOut = QString::fromUtf8("无效或损坏的 MP3 文件");
        file_.close();
        return false;
    }

    mad_ = new Mp3MadState();
    mad_stream_init(&mad_->stream);
    mad_frame_init(&mad_->frame);
    mad_synth_init(&mad_->synth);

    file_.seek(info_.audioStart);
    eof_ = false;
    guardAppended_ = false;
    fifoLen_ = 0;
    fifoHead_ = 0;
    framePos_ = 0;
    rawDecodedSamples_ = 0;
    skipStartRemain_ = info_.startTrimSamples();
    rawTotalSamples_ = (info_.hasXing && info_.totalMpegFrames > 0)
        ? (qint64)info_.totalMpegFrames * (qint64)info_.samplesPerFrame
        : -1;

    // Decode initial frame(s) past encoder delay to verify stream health
    int tries = 0;
    while (fifoLen_ - fifoHead_ == 0 && !eof_ && tries < 16) {
        if (!decodeNextFrame(0)) break;
        ++tries;
    }
    if (fifoLen_ - fifoHead_ == 0 && eof_) {
        if (errOut) *errOut = QString::fromUtf8("MP3 无可解码音频帧");
        close();
        return false;
    }

    fmt_.sampleRate = info_.sampleRate;
    fmt_.channels = info_.channels;
    fmt_.bitsPerSample = 16;
    fmt_.bitrateKbps = info_.bitrateKbps;
    fmt_.isVbr = info_.isVbr;
    fmt_.totalFrames = info_.totalPcmFrames();
    if (fmt_.totalFrames < 0 && info_.bitrateKbps > 0) {
        qint64 audioBytes = info_.audioEnd - info_.audioStart;
        fmt_.totalFrames = (audioBytes * 8LL / (qint64)info_.bitrateKbps) * (qint64)info_.sampleRate / 1000LL;
    }
    fmt_.codecName = QLatin1String("MP3");
    return true;
}

void Mp3Decoder::close() {
    if (mad_) {
        mad_synth_finish(&mad_->synth);
        mad_frame_finish(&mad_->frame);
        mad_stream_finish(&mad_->stream);
        delete mad_;
        mad_ = 0;
    }
    if (file_.isOpen()) file_.close();
    fifoLen_ = 0;
    fifoHead_ = 0;
    framePos_ = 0;
    eof_ = false;
    guardAppended_ = false;
}

void Mp3Decoder::appendPcmFromSynth(int startSample, int endSample) {
    int ch = MAD_NCHANNELS(&mad_->frame.header) == 1 ? 1 : 2;
    const mad_fixed_t *left = mad_->synth.pcm.samples[0];
    const mad_fixed_t *right = mad_->synth.pcm.samples[1];
    qint32 *dst = mad_->pcmFrame;
    int out = 0;
    if (endSample - startSample > 1152) endSample = startSample + 1152;
    if (ch == 2) {
        for (int i = startSample; i < endSample; ++i) {
            dst[out++] = madToPcm24(left[i]);
            dst[out++] = madToPcm24(right[i]);
        }
    } else {
        for (int i = startSample; i < endSample; ++i) {
            qint32 s = madToPcm24(left[i]);
            dst[out++] = s;
            dst[out++] = s;
        }
    }
    fifoHead_ = 0;
    fifoLen_ = out;
}

bool Mp3Decoder::decodeNextFrame(int prerollCount) {
    if (!mad_ || eof_) return false;

    int badCount = 0;
    for (;;) {
        if (mad_->stream.buffer == NULL || mad_->stream.error == MAD_ERROR_BUFLEN) {
            size_t rem = 0;
            unsigned char *dst = mad_->inBuf;
            if (mad_->stream.next_frame) {
                rem = (size_t)(mad_->stream.bufend - mad_->stream.next_frame);
                if (rem > sizeof(mad_->inBuf)) rem = 0;
                if (rem > 0) memmove(mad_->inBuf, mad_->stream.next_frame, rem);
                dst = mad_->inBuf + rem;
            }
            qint64 leftInFile = info_.audioEnd - file_.pos();
            qint64 want = (qint64)(sizeof(mad_->inBuf) - rem - MAD_BUFFER_GUARD);
            if (leftInFile < want) want = leftInFile;
            qint64 n = (want > 0) ? file_.read((char*)dst, want) : 0;
            if (n <= 0) {
                if (!guardAppended_) {
                    guardAppended_ = true;
                    memset(dst, 0, MAD_BUFFER_GUARD);
                    mad_stream_buffer(&mad_->stream, mad_->inBuf, (unsigned long)(rem + MAD_BUFFER_GUARD));
                    mad_->stream.error = MAD_ERROR_NONE;
                } else {
                    eof_ = true;
                    return false;
                }
            } else {
                mad_stream_buffer(&mad_->stream, mad_->inBuf, (unsigned long)(rem + (size_t)n));
                mad_->stream.error = MAD_ERROR_NONE;
            }
        }

        if (mad_frame_decode(&mad_->frame, &mad_->stream)) {
            if (mad_->stream.error == MAD_ERROR_BUFLEN) continue;
            if (MAD_RECOVERABLE(mad_->stream.error)) {
                if (++badCount > 256) { eof_ = true; return false; }
                continue;
            }
            eof_ = true;
            return false;
        }

        mad_synth_frame(&mad_->synth, &mad_->frame);
        int len = mad_->synth.pcm.length;
        if (prerollCount > 0) {
            --prerollCount;
            continue;
        }

        int start = 0;
        int end = len;

        if (skipStartRemain_ > 0) {
            int drop = qMin(skipStartRemain_, len);
            start += drop;
            skipStartRemain_ -= drop;
        }

        if (rawTotalSamples_ > 0 && info_.hasLame) {
            int endTrim = info_.encoderPadding - 529;
            if (endTrim < 0) endTrim = 0;
            qint64 validEnd = rawTotalSamples_ - endTrim;
            qint64 blockStart = rawDecodedSamples_;
            qint64 blockEnd = blockStart + len;
            if (blockStart + start >= validEnd) {
                rawDecodedSamples_ = blockEnd;
                eof_ = true;
                return false;
            }
            if (blockEnd > validEnd) {
                end = (int)(validEnd - blockStart);
                eof_ = true;
            }
        }
        rawDecodedSamples_ += len;

        if (end > start) {
            appendPcmFromSynth(start, end);
            return true;
        }
        if (eof_) return false;
    }
}

int Mp3Decoder::read(qint32 *out24Stereo, int frames) {
    if (!mad_ || frames <= 0 || !out24Stereo) return 0;

    int copied = 0;
    while (copied < frames) {
        int availFrames = (fifoLen_ - fifoHead_) / 2;
        if (availFrames <= 0) {
            fifoLen_ = 0;
            fifoHead_ = 0;
            if (eof_ || !decodeNextFrame(0)) break;
            availFrames = (fifoLen_ - fifoHead_) / 2;
            if (availFrames <= 0) continue;
        }
        int take = qMin(frames - copied, availFrames);
        memcpy(out24Stereo + copied * 2, mad_->pcmFrame + fifoHead_, (size_t)take * 2 * sizeof(qint32));
        fifoHead_ += take * 2;
        copied += take;
        framePos_ += take;
        if (fifoHead_ >= fifoLen_) {
            fifoLen_ = 0;
            fifoHead_ = 0;
        }
    }
    return copied;
}

bool Mp3Decoder::seekToFrame(qint64 frame) {
    if (!mad_ || fmt_.totalFrames <= 0) return false;
    if (frame < 0) frame = 0;
    if (frame > fmt_.totalFrames) frame = fmt_.totalFrames;

    double frac = (double)frame / (double)fmt_.totalFrames;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;

    qint64 audioBytes = info_.audioEnd - info_.audioStart;
    qint64 byteOff = 0;
    if (info_.hasToc) {
        double pct = frac * 100.0;
        int idx = qBound(0, (int)pct, 99);
        double a = (double)info_.toc[idx];
        double b = (idx < 99) ? (double)info_.toc[idx + 1] : 256.0;
        double interp = a + (b - a) * (pct - idx);
        qint64 total = info_.totalBytes > 0 ? (qint64)info_.totalBytes : audioBytes;
        byteOff = (qint64)(interp / 256.0 * (double)total);
    } else {
        byteOff = (qint64)(frac * (double)audioBytes);
    }

    qint64 targetPos = qBound(info_.audioStart, info_.audioStart + byteOff, info_.audioEnd);
    file_.seek(targetPos);

    mad_stream_finish(&mad_->stream);
    mad_frame_finish(&mad_->frame);
    mad_synth_finish(&mad_->synth);
    mad_stream_init(&mad_->stream);
    mad_frame_init(&mad_->frame);
    mad_synth_init(&mad_->synth);

    fifoLen_ = 0;
    fifoHead_ = 0;
    eof_ = false;
    guardAppended_ = false;
    skipStartRemain_ = (frame == 0) ? info_.startTrimSamples() : 0;
    framePos_ = frame;
    rawDecodedSamples_ = frame + info_.startTrimSamples();

    // Decode 1 preroll frame silently for MDCT bit-reservoir convergence when seeking mid-track
    if (frame > 0) {
        decodeNextFrame(1);
    }
    return true;
}

} // namespace cr
