#include "audio/WavDecoder.h"
#include "dsp/Fixed.h"
#include <string.h>

namespace cr {

static quint32 le32(const unsigned char *p) {
    return (quint32)p[0] | ((quint32)p[1] << 8) | ((quint32)p[2] << 16) | ((quint32)p[3] << 24);
}
static quint16 le16(const unsigned char *p) {
    return (quint16)(p[0] | (p[1] << 8));
}

WavDecoder::WavDecoder()
    : dataOffset_(0), dataSize_(0), framePos_(0), blockAlign_(4), isFloat_(false) {}

WavDecoder::~WavDecoder() { close(); }

bool WavDecoder::open(const QString &path, QString *errOut) {
    close();
    file_.setFileName(path);
    if (!file_.open(QIODevice::ReadOnly)) {
        if (errOut) *errOut = QString::fromUtf8("无法打开 WAV 文件");
        return false;
    }

    QByteArray hdr = file_.read(12);
    if (hdr.size() != 12 || memcmp(hdr.constData(), "RIFF", 4) != 0 ||
        memcmp(hdr.constData() + 8, "WAVE", 4) != 0) {
        if (errOut) *errOut = QString::fromUtf8("无效的 WAV 文件头");
        file_.close();
        return false;
    }

    bool gotFmt = false, gotData = false;
    quint16 audioFmt = 0, ch = 0, bps = 0;
    quint32 sr = 0;

    qint64 pos = 12;
    qint64 fileSize = file_.size();
    while (pos + 8 <= fileSize) {
        file_.seek(pos);
        QByteArray chHdr = file_.read(8);
        if (chHdr.size() != 8) break;
        const unsigned char *cp = (const unsigned char*)chHdr.constData();
        quint32 csz = le32(cp + 4);
        qint64 payloadPos = pos + 8;

        if (memcmp(cp, "fmt ", 4) == 0 && csz >= 16) {
            QByteArray fb = file_.read(qMin((quint32)64, csz));
            if (fb.size() < 16) break;
            const unsigned char *fp = (const unsigned char*)fb.constData();
            audioFmt = le16(fp);
            ch = le16(fp + 2);
            sr = le32(fp + 4);
            blockAlign_ = le16(fp + 12);
            bps = le16(fp + 14);
            if (audioFmt == 0xFFFE && fb.size() >= 40) {
                quint16 subFmt = le16(fp + 24);
                audioFmt = subFmt;
            }
            gotFmt = true;
        } else if (memcmp(cp, "data", 4) == 0) {
            dataOffset_ = payloadPos;
            dataSize_ = qMin((qint64)csz, fileSize - payloadPos);
            gotData = true;
            if (gotFmt) break;
        }

        qint64 nextPos = payloadPos + (qint64)csz + (csz & 1);
        if (nextPos <= pos) break;
        pos = nextPos;
    }

    if (!gotFmt || !gotData || ch < 1 || ch > 2 || sr == 0 || blockAlign_ <= 0) {
        if (errOut) *errOut = QString::fromUtf8("不支持的 WAV 格式");
        file_.close();
        return false;
    }

    isFloat_ = (audioFmt == 3);
    if (audioFmt != 1 && audioFmt != 3) {
        if (errOut) *errOut = QString::fromUtf8("不支持压缩 WAV 格式");
        file_.close();
        return false;
    }
    if ((audioFmt == 1 && bps != 8 && bps != 16 && bps != 24 && bps != 32) ||
        (audioFmt == 3 && bps != 32)) {
        if (errOut) *errOut = QString::fromUtf8("不支持的 WAV 位深");
        file_.close();
        return false;
    }

    fmt_.sampleRate = (int)sr;
    fmt_.channels = (int)ch;
    fmt_.bitsPerSample = (int)bps;
    fmt_.bitrateKbps = (int)((qint64)sr * ch * bps / 1000);
    fmt_.isVbr = false;
    fmt_.totalFrames = dataSize_ / blockAlign_;
    fmt_.codecName = QLatin1String("WAV");

    framePos_ = 0;
    file_.seek(dataOffset_);
    return true;
}

void WavDecoder::close() {
    if (file_.isOpen()) file_.close();
    dataOffset_ = dataSize_ = framePos_ = 0;
}

int WavDecoder::read(qint32 *out24Stereo, int frames) {
    if (!file_.isOpen() || frames <= 0 || !out24Stereo) return 0;
    qint64 rem = fmt_.totalFrames - framePos_;
    if (rem <= 0) return 0;
    int want = (int)qMin((qint64)frames, rem);
    int needBytes = want * blockAlign_;
    if (ioBuf_.size() < needBytes) ioBuf_.resize(needBytes);

    qint64 gotBytes = file_.read(ioBuf_.data(), needBytes);
    if (gotBytes <= 0) return 0;
    int gotFrames = (int)(gotBytes / blockAlign_);
    const unsigned char *p = (const unsigned char*)ioBuf_.constData();
    int bps = fmt_.bitsPerSample;
    int ch = fmt_.channels;

    if (!isFloat_ && bps == 16 && blockAlign_ == ch * 2) {
        if (ch == 2) {
            const int total = gotFrames * 2;
            for (int i = 0; i < total; ++i) {
                const unsigned char *s = p + i * 2;
                qint16 v = (qint16)(s[0] | (s[1] << 8));
                out24Stereo[i] = ((qint32)v) << 8;
            }
        } else {
            for (int i = 0; i < gotFrames; ++i) {
                const unsigned char *s = p + i * 2;
                qint32 v = ((qint32)(qint16)(s[0] | (s[1] << 8))) << 8;
                out24Stereo[i * 2] = v;
                out24Stereo[i * 2 + 1] = v;
            }
        }
    } else if (!isFloat_ && bps == 24 && blockAlign_ == ch * 3) {
        if (ch == 2) {
            const int total = gotFrames * 2;
            for (int i = 0; i < total; ++i) {
                const unsigned char *s = p + i * 3;
                out24Stereo[i] = (qint32)s[0] | ((qint32)s[1] << 8) | ((qint32)(signed char)s[2] << 16);
            }
        } else {
            for (int i = 0; i < gotFrames; ++i) {
                const unsigned char *s = p + i * 3;
                qint32 v = (qint32)s[0] | ((qint32)s[1] << 8) | ((qint32)(signed char)s[2] << 16);
                out24Stereo[i * 2] = v;
                out24Stereo[i * 2 + 1] = v;
            }
        }
    } else if (!isFloat_ && bps == 32 && blockAlign_ == ch * 4) {
        if (ch == 2) {
            const int total = gotFrames * 2;
            for (int i = 0; i < total; ++i) {
                const unsigned char *s = p + i * 4;
                qint32 v = (qint32)((quint32)s[0] | ((quint32)s[1] << 8) |
                                    ((quint32)s[2] << 16) | ((quint32)s[3] << 24));
                out24Stereo[i] = v >> 8;
            }
        } else {
            for (int i = 0; i < gotFrames; ++i) {
                const unsigned char *s = p + i * 4;
                qint32 v = ((qint32)((quint32)s[0] | ((quint32)s[1] << 8) |
                                     ((quint32)s[2] << 16) | ((quint32)s[3] << 24))) >> 8;
                out24Stereo[i * 2] = v;
                out24Stereo[i * 2 + 1] = v;
            }
        }
    } else {
        for (int i = 0; i < gotFrames; ++i) {
            qint32 vals[2] = {0, 0};
            for (int c = 0; c < ch; ++c) {
                const unsigned char *s = p + i * blockAlign_ + c * (bps / 8);
                if (isFloat_) {
                    float fv = 0.0f;
                    memcpy(&fv, s, 4);
                    vals[c] = clamp24((qint64)(fv * (float)kPcm24One));
                } else {
                    vals[c] = ((qint32)s[0] - 128) << 16;
                }
            }
            out24Stereo[i * 2] = vals[0];
            out24Stereo[i * 2 + 1] = (ch == 2) ? vals[1] : vals[0];
        }
    }

    framePos_ += gotFrames;
    return gotFrames;
}

bool WavDecoder::seekToFrame(qint64 frame) {
    if (!file_.isOpen()) return false;
    if (frame < 0) frame = 0;
    if (frame > fmt_.totalFrames) frame = fmt_.totalFrames;
    if (!file_.seek(dataOffset_ + frame * blockAlign_)) return false;
    framePos_ = frame;
    return true;
}

} // namespace cr
