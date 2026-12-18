#ifndef CRESCENDO_LIBRARY_TEXTDECODE_H
#define CRESCENDO_LIBRARY_TEXTDECODE_H

#include <QByteArray>
#include <QString>

namespace cr {

class TextDecode {
public:
    // Decode ID3/APE text frame bytes:
    // encoding: 0=ISO-8859-1/GBK, 1=UTF-16 w/ BOM, 2=UTF-16BE, 3=UTF-8
    static QString decodeId3(const QByteArray &raw, int encoding);

    // Decode unknown 8-bit text (ID3v1, .lrc, .cue, .m3u) trying UTF-8 then GBK/GB18030.
    static QString decodeAuto(const QByteArray &raw);

    static bool isValidUtf8(const QByteArray &raw);
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_TEXTDECODE_H
