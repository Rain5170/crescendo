#include "library/TextDecode.h"
#include "core/Settings.h"
#include <QTextCodec>

namespace cr {

static QByteArray stripTrailingZeros(const QByteArray &raw) {
    int end = raw.size();
    while (end > 0 && raw.at(end - 1) == '\0') --end;
    return raw.left(end);
}

static QString decodeGbk(const QByteArray &raw) {
    QTextCodec *c = QTextCodec::codecForName("GBK");
    if (!c) c = QTextCodec::codecForName("GB18030");
    if (!c) c = QTextCodec::codecForName("System");
    if (c) return c->toUnicode(raw).trimmed();
    return QString::fromLatin1(raw).trimmed();
}

bool TextDecode::isValidUtf8(const QByteArray &raw) {
    const unsigned char *p = (const unsigned char*)raw.constData();
    int n = raw.size();
    int i = 0;
    while (i < n) {
        unsigned char c = p[i];
        if (c < 0x80) { ++i; continue; }
        int need = 0;
        quint32 cp = 0;
        if ((c & 0xE0) == 0xC0)      { need = 1; cp = c & 0x1F; if (cp < 2) return false; }
        else if ((c & 0xF0) == 0xE0) { need = 2; cp = c & 0x0F; }
        else if ((c & 0xF8) == 0xF0) { need = 3; cp = c & 0x07; }
        else return false;
        if (i + need >= n) return false;
        for (int k = 1; k <= need; ++k) {
            unsigned char nx = p[i + k];
            if ((nx & 0xC0) != 0x80) return false;
            cp = (cp << 6) | (nx & 0x3F);
        }
        if (need == 2 && cp < 0x800) return false;
        if (need == 3 && (cp < 0x10000 || cp > 0x10FFFF)) return false;
        i += need + 1;
    }
    return true;
}

static bool hasHighBytes(const QByteArray &raw) {
    for (int i = 0; i < raw.size(); ++i) {
        if ((unsigned char)raw.at(i) >= 0x80) return true;
    }
    return false;
}

static QString decodeUtf16Bytes(const QByteArray &raw, bool forceBe) {
    if (raw.size() < 2) return QString();
    const unsigned char *p = (const unsigned char*)raw.constData();
    int off = 0;
    bool le = !forceBe;
    if (p[0] == 0xFF && p[1] == 0xFE)      { le = true; off = 2; }
    else if (p[0] == 0xFE && p[1] == 0xFF) { le = false; off = 2; }

    int nPairs = (raw.size() - off) / 2;
    QString out;
    out.reserve(nPairs);
    for (int i = 0; i < nPairs; ++i) {
        int idx = off + i * 2;
        ushort u = le ? (ushort)(p[idx] | (p[idx + 1] << 8))
                      : (ushort)((p[idx] << 8) | p[idx + 1]);
        if (u == 0) break;
        out.append(QChar(u));
    }
    return out.trimmed();
}

QString TextDecode::decodeId3(const QByteArray &raw, int encoding) {
    if (raw.isEmpty()) return QString();
    if (encoding == 1) return decodeUtf16Bytes(raw, false);
    if (encoding == 2) return decodeUtf16Bytes(raw, true);

    QByteArray clean = stripTrailingZeros(raw);
    if (clean.isEmpty()) return QString();
    if (encoding == 3) {
        return QString::fromUtf8(clean).trimmed();
    }

    // encoding == 0 (ISO-8859-1, often contains raw GBK in Chinese MP3s)
    Settings::TagEncoding mode = Settings::instance().tagEncoding;
    if (mode == Settings::EncLatin1) {
        return QString::fromLatin1(clean).trimmed();
    }
    if (mode == Settings::EncGbk) {
        return decodeGbk(clean);
    }
    if (hasHighBytes(clean)) {
        if (isValidUtf8(clean)) {
            QString u = QString::fromUtf8(clean).trimmed();
            if (!u.contains(QChar::ReplacementCharacter)) return u;
        }
        return decodeGbk(clean);
    }
    return QString::fromLatin1(clean).trimmed();
}

QString TextDecode::decodeAuto(const QByteArray &raw) {
    if (raw.isEmpty()) return QString();
    const unsigned char *p = (const unsigned char*)raw.constData();
    if (raw.size() >= 3 && p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) {
        return QString::fromUtf8(stripTrailingZeros(raw.mid(3))).trimmed();
    }
    if (raw.size() >= 2 && ((p[0] == 0xFF && p[1] == 0xFE) || (p[0] == 0xFE && p[1] == 0xFF))) {
        return decodeUtf16Bytes(raw, false);
    }

    QByteArray clean = stripTrailingZeros(raw);
    if (clean.isEmpty()) return QString();

    Settings::TagEncoding mode = Settings::instance().tagEncoding;
    if (mode == Settings::EncLatin1) return QString::fromLatin1(clean).trimmed();
    if (mode == Settings::EncGbk && hasHighBytes(clean)) return decodeGbk(clean);

    if (hasHighBytes(clean)) {
        if (isValidUtf8(clean)) {
            QString u = QString::fromUtf8(clean).trimmed();
            if (!u.contains(QChar::ReplacementCharacter)) return u;
        }
        return decodeGbk(clean);
    }
    return QString::fromUtf8(clean).trimmed();
}

} // namespace cr
