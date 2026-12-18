#include "audio/LameTag.h"
#include <string.h>

namespace cr {

static quint32 readBe32(const unsigned char *p) {
    return ((quint32)p[0] << 24) | ((quint32)p[1] << 16) | ((quint32)p[2] << 8) | (quint32)p[3];
}

static quint32 readLe32(const unsigned char *p) {
    return (quint32)p[0] | ((quint32)p[1] << 8) | ((quint32)p[2] << 16) | ((quint32)p[3] << 24);
}

static int calcMpegFrameSize(const unsigned char *h, int *outSr, int *outCh, int *outSpf, int *outBr, int *outSideOffset) {
    if (h[0] != 0xFF || (h[1] & 0xE0) != 0xE0) return 0;
    int verBits = (h[1] >> 3) & 0x03;
    int layerBits = (h[1] >> 1) & 0x03;
    int brIdx = (h[2] >> 4) & 0x0F;
    int srIdx = (h[2] >> 2) & 0x03;
    int pad = (h[2] >> 1) & 0x01;
    int mode = (h[3] >> 6) & 0x03;

    if (verBits == 1 || layerBits == 0 || brIdx == 0 || brIdx == 15 || srIdx == 3) return 0;

    static const int kSr[3][3] = {
        {44100, 48000, 32000}, // MPEG 1
        {22050, 24000, 16000}, // MPEG 2
        {11025, 12000,  8000}  // MPEG 2.5
    };
    static const int kBrV1L1[16] = {0,32,64,96,128,160,192,224,256,288,320,352,384,416,448,0};
    static const int kBrV1L2[16] = {0,32,48,56,64,80,96,112,128,160,192,224,256,320,384,0};
    static const int kBrV1L3[16] = {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
    static const int kBrV2L1[16] = {0,32,48,56,64,80,96,112,128,144,160,176,192,224,256,0};
    static const int kBrV2L23[16]= {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0};

    int verIdx = (verBits == 3) ? 0 : ((verBits == 2) ? 1 : 2);
    int sr = kSr[verIdx][srIdx];
    int layer = 4 - layerBits; // 1, 2, or 3
    int br = 0;
    if (verIdx == 0) {
        br = (layer == 1) ? kBrV1L1[brIdx] : (layer == 2 ? kBrV1L2[brIdx] : kBrV1L3[brIdx]);
    } else {
        br = (layer == 1) ? kBrV2L1[brIdx] : kBrV2L23[brIdx];
    }
    if (br <= 0) return 0;

    int spf = (layer == 1) ? 384 : ((verIdx == 0 || layer == 2) ? 1152 : 576);
    int frameLen = (layer == 1)
        ? ((12 * br * 1000 / sr + pad) * 4)
        : ((spf / 8) * br * 1000 / sr + pad);
    if (frameLen < 16) return 0;

    int ch = (mode == 3) ? 1 : 2;
    int sideLen = (verIdx == 0) ? (ch == 1 ? 17 : 32) : (ch == 1 ? 9 : 17);

    if (outSr) *outSr = sr;
    if (outCh) *outCh = ch;
    if (outSpf) *outSpf = spf;
    if (outBr) *outBr = br;
    if (outSideOffset) *outSideOffset = 4 + sideLen;
    return frameLen;
}

int Mp3StreamInfo::startTrimSamples() const {
    if (!hasLame) return 0;
    return encoderDelay + 529;
}

qint64 Mp3StreamInfo::totalPcmFrames() const {
    if (!hasXing || totalMpegFrames == 0) return -1;
    qint64 raw = (qint64)totalMpegFrames * (qint64)samplesPerFrame;
    if (hasLame) {
        qint64 trim = (qint64)encoderDelay + (qint64)encoderPadding;
        raw -= trim;
        if (raw < 0) raw = 0;
    }
    return raw;
}

static float parseLameRgField(quint16 raw16) {
    // Bit 15..13: name (1=radio, 2=audiophile), 12..10: orig, 9: sign, 8..0: gain*10
    int name = (raw16 >> 13) & 0x7;
    if (name != 1 && name != 2) return 0.0f;
    int mag = raw16 & 0x1FF;
    float db = (float)mag / 10.0f;
    if (raw16 & 0x200) db = -db;
    return db;
}

bool probeMp3Stream(QFile &file, Mp3StreamInfo &info) {
    info = Mp3StreamInfo();
    qint64 fileSize = file.size();
    if (fileSize < 16) return false;

    info.audioStart = 0;
    info.audioEnd = fileSize;

    // 1. Skip ID3v2 header
    file.seek(0);
    QByteArray head10 = file.read(10);
    if (head10.size() == 10 && memcmp(head10.constData(), "ID3", 3) == 0) {
        const unsigned char *p = (const unsigned char*)head10.constData();
        quint32 sz = ((quint32)(p[6] & 0x7F) << 21) | ((quint32)(p[7] & 0x7F) << 14) |
                     ((quint32)(p[8] & 0x7F) << 7)  |  (quint32)(p[9] & 0x7F);
        qint64 endId3 = 10 + (qint64)sz;
        if (p[5] & 0x10) endId3 += 10; // optional footer
        if (endId3 < fileSize) info.audioStart = endId3;
    }

    // 2. Check ID3v1 / APEv2 footer at EOF
    if (info.audioEnd - info.audioStart >= 128) {
        file.seek(info.audioEnd - 128);
        QByteArray tail = file.read(128);
        if (tail.size() == 128 && memcmp(tail.constData(), "TAG", 3) == 0) {
            info.audioEnd -= 128;
        }
    }
    if (info.audioEnd - info.audioStart >= 32) {
        file.seek(info.audioEnd - 32);
        QByteArray apeFoot = file.read(32);
        if (apeFoot.size() == 32 && memcmp(apeFoot.constData(), "APETAGEX", 8) == 0) {
            quint32 tagSz = readLe32((const unsigned char*)apeFoot.constData() + 12);
            if (tagSz <= (quint32)(info.audioEnd - info.audioStart)) {
                info.audioEnd -= (qint64)tagSz + 32;
            }
        }
    }

    // 3. Find first valid MPEG sync frame (probe 4 KB first to avoid 64 KB microSD reads)
    QByteArray scan;
    const unsigned char *b = 0;
    int n = 0;
    int firstOff = -1;
    int sr = 44100, ch = 2, spf = 1152, br = 128, xingOff = 36, firstLen = 0;

    static const qint64 kProbeSizes[2] = { 4096, 65536 };
    for (int pass = 0; pass < 2 && firstOff < 0; ++pass) {
        qint64 want = qMin(kProbeSizes[pass], info.audioEnd - info.audioStart);
        if (want <= 0) break;
        if (pass == 1 && want <= (qint64)scan.size()) break;
        file.seek(info.audioStart);
        scan = file.read(want);
        b = (const unsigned char*)scan.constData();
        n = scan.size();

        for (int i = 0; i + 4 <= n; ++i) {
            int lsr = 0, lch = 0, lspf = 0, lbr = 0, lxoff = 0;
            int flen = calcMpegFrameSize(b + i, &lsr, &lch, &lspf, &lbr, &lxoff);
            if (flen <= 0) continue;
            // Validate either Xing/VBRI inside this frame or a matching next frame
            bool ok = false;
            if (i + lxoff + 4 <= n &&
                (memcmp(b + i + lxoff, "Xing", 4) == 0 || memcmp(b + i + lxoff, "Info", 4) == 0)) {
                ok = true;
            } else if (i + flen + 4 <= n) {
                int nsr = 0, nch = 0, nspf = 0, nbr = 0, nx = 0;
                if (calcMpegFrameSize(b + i + flen, &nsr, &nch, &nspf, &nbr, &nx) > 0 && nsr == lsr) {
                    ok = true;
                }
            } else if (info.audioStart + i + flen >= info.audioEnd - 16) {
                ok = true; // tiny 1-frame file
            }
            if (ok) {
                firstOff = i;
                sr = lsr; ch = lch; spf = lspf; br = lbr; xingOff = lxoff; firstLen = flen;
                break;
            }
        }
    }
    if (firstOff < 0) return false;

    info.audioStart += firstOff;
    info.sampleRate = sr;
    info.channels = ch;
    info.samplesPerFrame = spf;
    info.bitrateKbps = br;

    // 4. Parse Xing / Info / LAME header if present inside the first frame
    if (firstOff + xingOff + 8 <= n &&
        (memcmp(b + firstOff + xingOff, "Xing", 4) == 0 ||
         memcmp(b + firstOff + xingOff, "Info", 4) == 0)) {
        const unsigned char *xp = b + firstOff + xingOff;
        bool vbrTag = (memcmp(xp, "Xing", 4) == 0);
        info.hasXing = true;
        info.isVbr = vbrTag;
        quint32 flags = readBe32(xp + 4);
        int pos = 8;
        int avail = n - (firstOff + xingOff);
        if ((flags & 1) && pos + 4 <= avail) {
            info.totalMpegFrames = readBe32(xp + pos);
            pos += 4;
        }
        if ((flags & 2) && pos + 4 <= avail) {
            info.totalBytes = readBe32(xp + pos);
            pos += 4;
        }
        if ((flags & 4) && pos + 100 <= avail) {
            memcpy(info.toc, xp + pos, 100);
            info.hasToc = true;
            pos += 100;
        }
        if ((flags & 8) && pos + 4 <= avail) {
            pos += 4; // quality indicator
        }

        // LAME extension (at xp + pos, at least 36 bytes)
        if (pos + 24 <= avail &&
            (memcmp(xp + pos, "LAME", 4) == 0 || memcmp(xp + pos, "Lavf", 4) == 0 ||
             memcmp(xp + pos, "Lavc", 4) == 0 || memcmp(xp + pos, "GOGO", 4) == 0)) {
            const unsigned char *lp = xp + pos;
            info.hasLame = true;
            // Peak at offset 11..14, replaygain at 15..18, delay/pad at 21..23
            if (pos + 24 <= avail) {
                quint16 rgTrackRaw = ((quint16)lp[15] << 8) | lp[16];
                quint16 rgAlbumRaw = ((quint16)lp[17] << 8) | lp[18];
                if (((rgTrackRaw >> 13) & 7) == 1) {
                    info.replayGain.trackGainDb = parseLameRgField(rgTrackRaw);
                    info.replayGain.hasTrack = true;
                }
                if (((rgAlbumRaw >> 13) & 7) == 2) {
                    info.replayGain.albumGainDb = parseLameRgField(rgAlbumRaw);
                    info.replayGain.hasAlbum = true;
                }
                quint32 dp = ((quint32)lp[21] << 16) | ((quint32)lp[22] << 8) | (quint32)lp[23];
                info.encoderDelay = (int)((dp >> 12) & 0xFFF);
                info.encoderPadding = (int)(dp & 0xFFF);
                if (info.encoderDelay > 4096) info.encoderDelay = 0;
                if (info.encoderPadding > 4096) info.encoderPadding = 0;
            }
        }

        // Skip the Xing/Info metadata frame itself so audio begins on frame 1.
        // Note: Xing/Info totalMpegFrames already counts only audio frames.
        if (info.audioStart + firstLen < info.audioEnd) {
            info.audioStart += firstLen;
        }

        if (info.totalMpegFrames > 0 && info.sampleRate > 0) {
            double durSec = (double)info.totalMpegFrames * (double)info.samplesPerFrame / (double)info.sampleRate;
            if (durSec > 0.01) {
                qint64 bytes = info.totalBytes > 0 ? (qint64)info.totalBytes : (info.audioEnd - info.audioStart);
                info.bitrateKbps = (int)((double)bytes * 8.0 / durSec / 1000.0 + 0.5);
            }
        }
    }

    return true;
}

} // namespace cr
