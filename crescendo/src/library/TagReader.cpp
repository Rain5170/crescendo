#include "library/TagReader.h"
#include "library/CoverCache.h"
#include "library/TextDecode.h"
#include "audio/LameTag.h"
#include "core/AppStrings.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <string.h>

namespace cr {

static quint32 be32(const unsigned char *p) {
    return ((quint32)p[0] << 24) | ((quint32)p[1] << 16) | ((quint32)p[2] << 8) | p[3];
}
static quint32 be24(const unsigned char *p) {
    return ((quint32)p[0] << 16) | ((quint32)p[1] << 8) | p[2];
}
static quint32 le32(const unsigned char *p) {
    return (quint32)p[0] | ((quint32)p[1] << 8) | ((quint32)p[2] << 16) | ((quint32)p[3] << 24);
}
static quint32 syncsafe(const unsigned char *p) {
    return ((quint32)(p[0] & 0x7F) << 21) | ((quint32)(p[1] & 0x7F) << 14) |
           ((quint32)(p[2] & 0x7F) << 7)  |  (quint32)(p[3] & 0x7F);
}

static QByteArray removeUnsync(const QByteArray &in) {
    QByteArray out;
    out.reserve(in.size());
    for (int i = 0; i < in.size(); ++i) {
        unsigned char c = (unsigned char)in.at(i);
        out.append((char)c);
        if (c == 0xFF && i + 1 < in.size() && in.at(i + 1) == '\0') {
            ++i;
        }
    }
    return out;
}

static QString normalizeGenre(const QString &g) {
    QString s = g.trimmed();
    if (s.startsWith(QLatin1Char('(')) && s.contains(QLatin1Char(')'))) {
        int close = s.indexOf(QLatin1Char(')'));
        QString inner = s.mid(1, close - 1);
        QString rest = s.mid(close + 1).trimmed();
        if (!rest.isEmpty()) return rest;
        s = inner;
    }
    bool ok = false;
    int id = s.toInt(&ok);
    if (ok) {
        static const char *const kGenres[] = {
            "Blues","Classic Rock","Country","Dance","Disco","Funk","Grunge","Hip-Hop",
            "Jazz","Metal","New Age","Oldies","Other","Pop","R&B","Rap","Reggae","Rock"
        };
        if (id >= 0 && id < 18) return QLatin1String(kGenres[id]);
        if (id == 32) return QLatin1String("Classical");
    }
    return s;
}

static void parseReplayGainPair(const QString &key, const QString &val, ReplayGainInfo &rg) {
    QString k = key.trimmed().toUpper();
    QString v = val.trimmed();
    if (k == QLatin1String("REPLAYGAIN_TRACK_GAIN")) {
        v.remove(QLatin1String("dB"), Qt::CaseInsensitive);
        bool ok = false;
        float f = v.trimmed().toFloat(&ok);
        if (ok) { rg.trackGainDb = f; rg.hasTrack = true; }
    } else if (k == QLatin1String("REPLAYGAIN_TRACK_PEAK")) {
        bool ok = false;
        float f = v.toFloat(&ok);
        if (ok && f > 0.0f) rg.trackPeak = f;
    } else if (k == QLatin1String("REPLAYGAIN_ALBUM_GAIN")) {
        v.remove(QLatin1String("dB"), Qt::CaseInsensitive);
        bool ok = false;
        float f = v.trimmed().toFloat(&ok);
        if (ok) { rg.albumGainDb = f; rg.hasAlbum = true; }
    } else if (k == QLatin1String("REPLAYGAIN_ALBUM_PEAK")) {
        bool ok = false;
        float f = v.toFloat(&ok);
        if (ok && f > 0.0f) rg.albumPeak = f;
    }
}

struct DeferredCoverLoc {
    int kind;       // 0=none, 1=id3v2 APIC/PIC, 2=flac PICTURE
    qint64 offset;
    quint32 size;
    bool v22;
    bool unsync;
    DeferredCoverLoc() : kind(0), offset(0), size(0), v22(false), unsync(false) {}
};

static QByteArray extractId3ApicPayload(const QByteArray &rawFrame, bool v22, bool v24Unsync) {
    QByteArray frameData = v24Unsync ? removeUnsync(rawFrame) : rawFrame;
    if (frameData.size() <= 16) return QByteArray();
    int enc = (unsigned char)frameData[0];
    int cp = 1;
    if (v22) {
        cp += 3;
    } else {
        int mEnd = frameData.indexOf('\0', cp);
        if (mEnd < 0) return QByteArray();
        cp = mEnd + 1;
    }
    if (cp >= frameData.size()) return QByteArray();
    cp += 1; // picture type byte
    if (enc == 1 || enc == 2) {
        while (cp + 1 < frameData.size() &&
               !(frameData[cp] == '\0' && frameData[cp + 1] == '\0')) {
            cp += 2;
        }
        cp += 2;
    } else {
        int dEnd = frameData.indexOf('\0', cp);
        cp = (dEnd >= 0) ? (dEnd + 1) : frameData.size();
    }
    return (cp < frameData.size()) ? frameData.mid(cp) : QByteArray();
}

static bool isWantedId3Frame(const QByteArray &fid) {
    return fid == "TXXX" || fid == "TIT2" || fid == "TT2" ||
           fid == "TPE1" || fid == "TP1" || fid == "TALB" || fid == "TAL" ||
           fid == "TPE2" || fid == "TP2" || fid == "TCON" || fid == "TCO" ||
           fid == "TYER" || fid == "TDRC" || fid == "TYE" || fid == "TRCK" || fid == "TRK";
}

static void applyId3TextFrame(const QByteArray &fid, const QByteArray &frameData, TrackInfo &out) {
    if (frameData.size() < 2) return;
    int enc = (unsigned char)frameData[0];
    QByteArray txt = frameData.mid(1);
    if (fid == "TXXX") {
        int sep = -1;
        int sepLen = 1;
        if (enc == 1 || enc == 2) {
            for (int k = 0; k + 1 < txt.size(); k += 2) {
                if (txt[k] == '\0' && txt[k + 1] == '\0') { sep = k; sepLen = 2; break; }
            }
        } else {
            sep = txt.indexOf('\0');
        }
        if (sep > 0) {
            QString desc = TextDecode::decodeId3(txt.left(sep), enc);
            QString val = TextDecode::decodeId3(txt.mid(sep + sepLen), enc);
            parseReplayGainPair(desc, val, out.replayGain);
        }
        return;
    }
    QString s = TextDecode::decodeId3(txt, enc);
    if (fid == "TIT2" || fid == "TT2") out.title = s;
    else if (fid == "TPE1" || fid == "TP1") out.artist = s;
    else if (fid == "TALB" || fid == "TAL") out.album = s;
    else if (fid == "TPE2" || fid == "TP2") out.albumArtist = s;
    else if (fid == "TCON" || fid == "TCO") out.genre = normalizeGenre(s);
    else if (fid == "TYER" || fid == "TDRC" || fid == "TYE") {
        if (out.year == 0) out.year = s.left(4).toInt();
    } else if (fid == "TRCK" || fid == "TRK") {
        out.trackNumber = s.split(QLatin1Char('/')).first().toInt();
    }
}

static void parseId3v2(QFile &f, TrackInfo &out, QByteArray *coverOut, DeferredCoverLoc &covLoc, bool &hasEmbeddedCov) {
    f.seek(0);
    QByteArray hdr = f.read(10);
    if (hdr.size() != 10 || memcmp(hdr.constData(), "ID3", 3) != 0) return;

    int ver = (unsigned char)hdr[3];
    int flags = (unsigned char)hdr[5];
    quint32 tagSize = syncsafe((const unsigned char*)hdr.constData() + 6);
    if (tagSize == 0 || tagSize > 16U * 1024U * 1024U) return;

    bool v22 = (ver == 2);
    bool v24 = (ver >= 4);
    int hdrLen = v22 ? 6 : 10;
    bool wholeTagUnsync = ((flags & 0x80) && ver < 4);

    if (!wholeTagUnsync) {
        qint64 tagEnd = qMin(f.size(), (qint64)10 + (qint64)tagSize);
        if (flags & 0x40) {
            QByteArray ext = f.read(4);
            if (ext.size() != 4) return;
            const unsigned char *ep = (const unsigned char*)ext.constData();
            quint32 extSz = v24 ? syncsafe(ep) : (be32(ep) + 4);
            qint64 afterExt = 10 + (qint64)extSz;
            if (afterExt > 10 && afterExt <= tagEnd) f.seek(afterExt);
        }
        while (f.pos() + hdrLen <= tagEnd) {
            QByteArray fh = f.read(hdrLen);
            if (fh.size() != hdrLen) break;
            const unsigned char *p = (const unsigned char*)fh.constData();
            if (p[0] == 0) break;
            QByteArray fid((const char*)p, v22 ? 3 : 4);
            quint32 fsize = v22 ? be24(p + 3)
                                : (v24 ? syncsafe(p + 4) : be32(p + 4));
            int fflags = v22 ? 0 : ((p[8] << 8) | p[9]);
            qint64 dataPos = f.pos();
            qint64 nextPos = dataPos + (qint64)fsize;
            if (fsize == 0 || nextPos > tagEnd) break;

            if (fid == "APIC" || fid == "PIC") {
                hasEmbeddedCov = true;
                if (coverOut && coverOut->isEmpty() && covLoc.kind == 0 && fsize > 16 && fsize <= 6U * 1024U * 1024U) {
                    covLoc.kind = 1;
                    covLoc.offset = dataPos;
                    covLoc.size = fsize;
                    covLoc.v22 = v22;
                    covLoc.unsync = (v24 && (fflags & 0x02));
                }
                f.seek(nextPos);
                continue;
            }
            if (!isWantedId3Frame(fid) || fsize > 65536U) {
                f.seek(nextPos);
                continue;
            }
            QByteArray frameData = f.read((qint64)fsize);
            if (frameData.size() != (int)fsize) break;
            if (v24 && (fflags & 0x02)) frameData = removeUnsync(frameData);
            applyId3TextFrame(fid, frameData, out);
        }
        return;
    }

    // Legacy v2.2/v2.3 whole-tag unsync fallback
    quint32 readCap = qMin(tagSize, (quint32)(6U * 1024U * 1024U));
    QByteArray body = removeUnsync(f.read(readCap));
    const unsigned char *p = (const unsigned char*)body.constData();
    int n = body.size();
    int pos = 0;
    if ((flags & 0x40) && n >= 4) {
        quint32 extSz = (ver >= 4) ? syncsafe(p) : (be32(p) + 4);
        if (extSz < (quint32)n) pos += (int)extSz;
    }
    while (pos + hdrLen <= n) {
        if (p[pos] == 0) break;
        QByteArray fid((const char*)p + pos, v22 ? 3 : 4);
        quint32 fsize = v22 ? be24(p + pos + 3)
                            : (v24 ? syncsafe(p + pos + 4) : be32(p + pos + 4));
        int fflags = v22 ? 0 : ((p[pos + 8] << 8) | p[pos + 9]);
        pos += hdrLen;
        if (fsize == 0 || fsize > (quint32)(n - pos)) break;

        QByteArray frameData((const char*)p + pos, (int)fsize);
        pos += (int)fsize;
        if (v24 && (fflags & 0x02)) frameData = removeUnsync(frameData);

        if (fid == "APIC" || fid == "PIC") {
            hasEmbeddedCov = true;
            if (coverOut && coverOut->isEmpty()) {
                *coverOut = extractId3ApicPayload(frameData, v22, false);
            }
            continue;
        }
        if (isWantedId3Frame(fid)) {
            applyId3TextFrame(fid, frameData, out);
        }
    }
}

static void parseId3v1(QFile &f, TrackInfo &out) {
    qint64 sz = f.size();
    if (sz < 128) return;
    f.seek(sz - 128);
    QByteArray d = f.read(128);
    if (d.size() != 128 || memcmp(d.constData(), "TAG", 3) != 0) return;

    if (out.title.isEmpty())  out.title  = TextDecode::decodeAuto(d.mid(3, 30));
    if (out.artist.isEmpty()) out.artist = TextDecode::decodeAuto(d.mid(33, 30));
    if (out.album.isEmpty())  out.album  = TextDecode::decodeAuto(d.mid(63, 30));
    if (out.year == 0)        out.year   = QString::fromLatin1(d.constData() + 93, 4).trimmed().toInt();
    if (out.trackNumber == 0 && d[125] == '\0' && (unsigned char)d[126] != 0) {
        out.trackNumber = (unsigned char)d[126];
    }
    if (out.genre.isEmpty() && (unsigned char)d[127] < 192) {
        out.genre = normalizeGenre(QString::number((unsigned char)d[127]));
    }
}

static void parseApeTag(QFile &f, TrackInfo &out) {
    qint64 sz = f.size();
    if (sz < 32) return;
    qint64 footPos = sz - 32;
    for (int pass = 0; pass < 2; ++pass) {
        if (footPos < 32) break;
        f.seek(footPos);
        QByteArray foot = f.read(32);
        if (foot.size() == 32 && memcmp(foot.constData(), "APETAGEX", 8) == 0) {
            const unsigned char *fp = (const unsigned char*)foot.constData();
            quint32 tagSz = le32(fp + 12); // includes footer, excludes 32-byte header
            quint32 itemCount = le32(fp + 16);
            if (tagSz > 32 && tagSz <= 2U * 1024U * 1024U && (qint64)tagSz <= footPos + 32) {
                qint64 itemsStart = footPos + 32 - (qint64)tagSz;
                f.seek(itemsStart);
                QByteArray body = f.read((qint64)tagSz - 32);
                const unsigned char *p = (const unsigned char*)body.constData();
                int n = body.size();
                int pos = 0;
                for (quint32 i = 0; i < itemCount && pos + 8 <= n; ++i) {
                    quint32 valLen = le32(p + pos);
                    quint32 flags = le32(p + pos + 4);
                    pos += 8;
                    int nul = body.indexOf('\0', pos);
                    if (nul < 0) break;
                    QString key = QString::fromUtf8(body.constData() + pos, nul - pos).toUpper();
                    pos = nul + 1;
                    if (valLen > (quint32)(n - pos)) break;
                    if ((flags & 0x06) == 0) { // UTF-8 text item
                        QString val = QString::fromUtf8(body.constData() + pos, (int)valLen).trimmed();
                        if (key == QLatin1String("TITLE") && out.title.isEmpty()) out.title = val;
                        else if (key == QLatin1String("ARTIST") && out.artist.isEmpty()) out.artist = val;
                        else if (key == QLatin1String("ALBUM") && out.album.isEmpty()) out.album = val;
                        else if (key == QLatin1String("ALBUM ARTIST") && out.albumArtist.isEmpty()) out.albumArtist = val;
                        else if (key == QLatin1String("GENRE") && out.genre.isEmpty()) out.genre = normalizeGenre(val);
                        else if (key == QLatin1String("YEAR") && out.year == 0) out.year = val.left(4).toInt();
                        else if (key == QLatin1String("TRACK") && out.trackNumber == 0) out.trackNumber = val.split(QLatin1Char('/')).first().toInt();
                        else parseReplayGainPair(key, val, out.replayGain);
                    }
                    pos += (int)valLen;
                }
            }
            break;
        }
        footPos -= 128; // check before ID3v1
    }
}

static void parseVorbisCommentBlock(const QByteArray &d, TrackInfo &out) {
    const unsigned char *p = (const unsigned char*)d.constData();
    int n = d.size();
    if (n < 8) return;
    quint32 vendorLen = le32(p);
    int pos = 4 + (int)vendorLen;
    if (pos + 4 > n || vendorLen > (quint32)n) return;
    quint32 count = le32(p + pos);
    pos += 4;
    for (quint32 i = 0; i < count && pos + 4 <= n; ++i) {
        quint32 len = le32(p + pos);
        pos += 4;
        if (len > (quint32)(n - pos)) break;
        QByteArray entry((const char*)p + pos, (int)len);
        pos += (int)len;
        int eq = entry.indexOf('=');
        if (eq <= 0) continue;
        QString key = QString::fromUtf8(entry.left(eq)).trimmed().toUpper();
        QString val = QString::fromUtf8(entry.mid(eq + 1)).trimmed();
        if (key == QLatin1String("TITLE")) out.title = val;
        else if (key == QLatin1String("ARTIST")) out.artist = val;
        else if (key == QLatin1String("ALBUM")) out.album = val;
        else if (key == QLatin1String("ALBUMARTIST") || key == QLatin1String("ALBUM ARTIST")) out.albumArtist = val;
        else if (key == QLatin1String("GENRE")) out.genre = normalizeGenre(val);
        else if (key == QLatin1String("DATE") || key == QLatin1String("YEAR")) out.year = val.left(4).toInt();
        else if (key == QLatin1String("TRACKNUMBER")) out.trackNumber = val.split(QLatin1Char('/')).first().toInt();
        else parseReplayGainPair(key, val, out.replayGain);
    }
}

static void parseFlacFile(QFile &f, TrackInfo &out, QByteArray *coverOut, DeferredCoverLoc &covLoc, bool &hasEmbeddedCov) {
    f.seek(0);
    QByteArray magic = f.read(4);
    if (magic != "fLaC") return;
    out.codecName = QLatin1String("FLAC");
    out.isVbr = true;

    bool last = false;
    while (!last) {
        QByteArray bh = f.read(4);
        if (bh.size() != 4) break;
        const unsigned char *h = (const unsigned char*)bh.constData();
        last = (h[0] & 0x80) != 0;
        int btype = h[0] & 0x7F;
        quint32 blen = be24(h + 1);
        if (blen > 8U * 1024U * 1024U) break;

        if (btype == 0 && blen >= 18) {
            QByteArray si = f.read((qint64)blen);
            if (si.size() < 18) break;
            const unsigned char *s = (const unsigned char*)si.constData();
            out.sampleRate = (s[10] << 12) | (s[11] << 4) | (s[12] >> 4);
            out.channels = ((s[12] >> 1) & 0x7) + 1;
            out.bitsPerSample = (((s[12] & 0x1) << 4) | ((s[13] >> 4) & 0xF)) + 1;
            qint64 totalSamples = ((qint64)(s[13] & 0xF) << 32) |
                                  ((qint64)s[14] << 24) | ((qint64)s[15] << 16) |
                                  ((qint64)s[16] << 8) | (qint64)s[17];
            if (out.sampleRate > 0 && totalSamples > 0) {
                out.durationMs = totalSamples * 1000LL / (qint64)out.sampleRate;
                if (out.durationMs > 0) {
                    out.bitrateKbps = (int)((double)out.fileSize * 8.0 / ((double)out.durationMs / 1000.0) / 1000.0 + 0.5);
                }
            }
        } else if (btype == 4 && blen <= 1024U * 1024U) {
            QByteArray vc = f.read((qint64)blen);
            parseVorbisCommentBlock(vc, out);
        } else if (btype == 6 && coverOut && coverOut->isEmpty() && blen >= 32 && blen <= 6U * 1024U * 1024U) {
            hasEmbeddedCov = true;
            if (covLoc.kind == 0) {
                covLoc.kind = 2;
                covLoc.offset = f.pos();
                covLoc.size = blen;
            }
            f.seek(f.pos() + (qint64)blen);
        } else {
            if (btype == 6) hasEmbeddedCov = true;
            f.seek(f.pos() + (qint64)blen);
        }
    }
}

static void parseMp4Atom(const unsigned char *buf, int len, TrackInfo &out, QByteArray *coverOut) {
    int pos = 0;
    while (pos + 8 <= len) {
        quint32 sz = be32(buf + pos);
        QByteArray id((const char*)buf + pos + 4, 4);
        if (sz < 8 || pos + (int)sz > len) break;
        const unsigned char *payload = buf + pos + 8;
        int plen = (int)sz - 8;

        if (id == "moov" || id == "udta" || id == "ilst" || id == "trak" || id == "mdia") {
            parseMp4Atom(payload, plen, out, coverOut);
        } else if (id == "meta" && plen > 4) {
            parseMp4Atom(payload + 4, plen - 4, out, coverOut);
        } else if (id == "mvhd" && plen >= 20) {
            int ver = payload[0];
            quint32 ts = (ver == 1 && plen >= 32) ? be32(payload + 20) : be32(payload + 12);
            qint64 dur = (ver == 1 && plen >= 32)
                ? (((qint64)be32(payload + 24) << 32) | be32(payload + 28))
                : (qint64)be32(payload + 16);
            if (ts > 0 && dur > 0) {
                out.durationMs = dur * 1000LL / (qint64)ts;
            }
        } else if (plen >= 16 && memcmp(payload + 4, "data", 4) == 0) {
            quint32 dsz = be32(payload);
            if (dsz >= 16 && (int)dsz <= plen) {
                quint32 dtype = be32(payload + 8);
                QByteArray val((const char*)payload + 16, (int)dsz - 16);
                if (id == "\xA9" "nam") out.title = QString::fromUtf8(val).trimmed();
                else if (id == "\xA9" "ART") out.artist = QString::fromUtf8(val).trimmed();
                else if (id == "\xA9" "alb") out.album = QString::fromUtf8(val).trimmed();
                else if (id == "aART") out.albumArtist = QString::fromUtf8(val).trimmed();
                else if (id == "\xA9" "gen") out.genre = normalizeGenre(QString::fromUtf8(val));
                else if (id == "\xA9" "day") out.year = QString::fromUtf8(val).trimmed().left(4).toInt();
                else if (id == "trkn" && val.size() >= 4) {
                    out.trackNumber = ((unsigned char)val[2] << 8) | (unsigned char)val[3];
                } else if (id == "covr" && coverOut && coverOut->isEmpty() && (dtype == 13 || dtype == 14 || dtype == 0)) {
                    *coverOut = val;
                }
            }
        }
        pos += (int)sz;
    }
}

static void parseMp4File(QFile &f, TrackInfo &out, QByteArray *coverOut) {
    out.codecName = QLatin1String("AAC");
    f.seek(0);
    qint64 fsz = f.size();
    qint64 pos = 0;
    while (pos + 8 <= fsz) {
        f.seek(pos);
        QByteArray h = f.read(8);
        if (h.size() != 8) break;
        quint32 sz = be32((const unsigned char*)h.constData());
        if (sz < 8) break;
        if (memcmp(h.constData() + 4, "moov", 4) == 0 && sz <= 8U * 1024U * 1024U) {
            QByteArray moov = f.read((qint64)sz - 8);
            parseMp4Atom((const unsigned char*)moov.constData(), moov.size(), out, coverOut);
            break;
        }
        pos += (qint64)sz;
    }
    if (out.durationMs > 0) {
        out.bitrateKbps = (int)((double)out.fileSize * 8.0 / ((double)out.durationMs / 1000.0) / 1000.0 + 0.5);
    }
}

static void parseWavMetadata(QFile &f, TrackInfo &out) {
    f.seek(0);
    QByteArray hdr = f.read(12);
    if (hdr.size() != 12 || memcmp(hdr.constData(), "RIFF", 4) != 0 ||
        memcmp(hdr.constData() + 8, "WAVE", 4) != 0) return;
    out.codecName = QLatin1String("WAV");

    qint64 fsz = f.size();
    qint64 pos = 12;
    qint64 dataBytes = 0;
    int byteRate = 0;

    while (pos + 8 <= fsz) {
        f.seek(pos);
        QByteArray ch = f.read(8);
        if (ch.size() != 8) break;
        quint32 csz = le32((const unsigned char*)ch.constData() + 4);
        if (memcmp(ch.constData(), "fmt ", 4) == 0 && csz >= 16) {
            QByteArray fb = f.read(16);
            if (fb.size() == 16) {
                const unsigned char *fp = (const unsigned char*)fb.constData();
                out.channels = fp[2] | (fp[3] << 8);
                out.sampleRate = (int)le32(fp + 4);
                byteRate = (int)le32(fp + 8);
                out.bitsPerSample = fp[14] | (fp[15] << 8);
                out.bitrateKbps = byteRate * 8 / 1000;
            }
        } else if (memcmp(ch.constData(), "data", 4) == 0) {
            dataBytes = (qint64)csz;
        } else if (memcmp(ch.constData(), "LIST", 4) == 0 && csz >= 4 && csz <= 65536) {
            QByteArray list = f.read((qint64)csz);
            if (list.size() >= 4 && memcmp(list.constData(), "INFO", 4) == 0) {
                int i = 4;
                while (i + 8 <= list.size()) {
                    QByteArray sub(list.constData() + i, 4);
                    quint32 sl = le32((const unsigned char*)list.constData() + i + 4);
                    i += 8;
                    if (sl > (quint32)(list.size() - i)) break;
                    QString val = TextDecode::decodeAuto(QByteArray(list.constData() + i, (int)sl));
                    if (sub == "INAM") out.title = val;
                    else if (sub == "IART") out.artist = val;
                    else if (sub == "IPRD") out.album = val;
                    else if (sub == "IGNR") out.genre = val;
                    else if (sub == "ICRD") out.year = val.left(4).toInt();
                    else if (sub == "ITRK") out.trackNumber = val.toInt();
                    i += (int)sl + (sl & 1);
                }
            }
        }
        qint64 nx = pos + 8 + (qint64)csz + (csz & 1);
        if (nx <= pos) break;
        pos = nx;
    }
    if (byteRate > 0 && dataBytes > 0) {
        out.durationMs = dataBytes * 1000LL / (qint64)byteRate;
    }
}

bool TagReader::readTrack(const QString &path, TrackInfo &out, QByteArray *coverOut) {
    QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) return false;

    out = TrackInfo();
    out.path = QDir::cleanPath(fi.absoluteFilePath());
    out.fileName = fi.fileName();
    out.folderPath = QDir::cleanPath(fi.absolutePath());
    out.fileSize = fi.size();
    out.mtimeSec = fi.lastModified().toTime_t();

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;

    QString ext = fi.suffix().toLower();
    DeferredCoverLoc covLoc;
    bool hasEmbeddedCov = false;
    if (ext == QLatin1String("mp3")) {
        parseId3v2(f, out, coverOut, covLoc, hasEmbeddedCov);
        parseId3v1(f, out);
        parseApeTag(f, out);

        Mp3StreamInfo msi;
        if (probeMp3Stream(f, msi)) {
            out.sampleRate = msi.sampleRate;
            out.channels = msi.channels;
            out.bitsPerSample = 16;
            out.bitrateKbps = msi.bitrateKbps;
            out.isVbr = msi.isVbr;
            out.codecName = QLatin1String("MP3");
            qint64 pcmFrames = msi.totalPcmFrames();
            if (pcmFrames > 0 && msi.sampleRate > 0) {
                out.durationMs = pcmFrames * 1000LL / (qint64)msi.sampleRate;
            } else if (msi.bitrateKbps > 0) {
                out.durationMs = (msi.audioEnd - msi.audioStart) * 8LL / (qint64)msi.bitrateKbps;
            }
            if (!out.replayGain.hasTrack && msi.replayGain.hasTrack) {
                out.replayGain.trackGainDb = msi.replayGain.trackGainDb;
                out.replayGain.hasTrack = true;
            }
            if (!out.replayGain.hasAlbum && msi.replayGain.hasAlbum) {
                out.replayGain.albumGainDb = msi.replayGain.albumGainDb;
                out.replayGain.hasAlbum = true;
            }
        } else {
            out.codecName = QLatin1String("MP3");
        }
    } else if (ext == QLatin1String("flac")) {
        parseFlacFile(f, out, coverOut, covLoc, hasEmbeddedCov);
    } else if (ext == QLatin1String("wav")) {
        parseWavMetadata(f, out);
    } else if (ext == QLatin1String("m4a") || ext == QLatin1String("mp4") || ext == QLatin1String("aac")) {
        parseMp4File(f, out, coverOut);
    } else if (ext == QLatin1String("wma") || ext == QLatin1String("amr")) {
        out.codecName = ext.toUpper();
    }

    // Filename fallback ("Artist - Title") before computing albumKey
    if (out.title.isEmpty()) {
        QString base = fi.completeBaseName();
        int sep = base.indexOf(QLatin1String(" - "));
        if (sep > 0) {
            if (out.artist.isEmpty()) out.artist = base.left(sep).trimmed();
            out.title = base.mid(sep + 3).trimmed();
        } else {
            out.title = base;
        }
    }
    if (out.artist.isEmpty()) out.artist = trStr(Strings::UnknownArtist);
    if (out.album.isEmpty())  out.album  = trStr(Strings::UnknownAlbum);

    QString aa = out.albumArtist.isEmpty() ? out.artist : out.albumArtist;
    out.albumKey = out.album + QLatin1String("|") + aa;

    // Only read multi-MB embedded cover from microSD if caller wants it AND disk cache does not exist yet!
    if (coverOut && coverOut->isEmpty() && covLoc.kind != 0 &&
        !CoverCache::instance().hasDiskCache(out.albumKey)) {
        f.seek(covLoc.offset);
        QByteArray raw = f.read((qint64)covLoc.size);
        if (covLoc.kind == 1) {
            *coverOut = extractId3ApicPayload(raw, covLoc.v22, covLoc.unsync);
        } else if (covLoc.kind == 2 && raw.size() >= 32) {
            const unsigned char *q = (const unsigned char*)raw.constData();
            quint32 mlen = be32(q + 4);
            int off = 8 + (int)mlen;
            if (off + 4 <= raw.size()) {
                quint32 dlen = be32(q + off);
                off += 4 + (int)dlen + 16;
                if (off + 4 <= raw.size()) {
                    quint32 imgLen = be32(q + off);
                    off += 4;
                    if (off + (int)imgLen <= raw.size()) {
                        *coverOut = raw.mid(off, (int)imgLen);
                    }
                }
            }
        }
    }
    f.close();

    out.hasCover = hasEmbeddedCov || (coverOut && !coverOut->isEmpty());
    return true;
}

QString TagReader::findFolderCover(const QString &folderPath) {
    static const char *const kNames[] = {
        "cover.jpg", "cover.png", "folder.jpg", "folder.png",
        "front.jpg", "front.png", "album.jpg", "album.png"
    };
    QDir d(folderPath);
    for (int i = 0; i < 8; ++i) {
        QString p = d.absoluteFilePath(QLatin1String(kNames[i]));
        if (QFileInfo(p).exists()) return p;
    }
    return QString();
}

} // namespace cr
