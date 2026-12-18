#include "audio/DecoderFactory.h"
#include "audio/WavDecoder.h"
#include "audio/Mp3Decoder.h"
#include "audio/FlacDecoder.h"
#include <QFileInfo>

namespace cr {

static QString normExt(const QString &pathOrExt) {
    QString s = pathOrExt;
    if (s.contains(QLatin1Char('.'))) {
        s = QFileInfo(s).suffix();
    }
    return s.toLower();
}

bool DecoderFactory::isSoftwareSupported(const QString &pathOrExt) {
    QString ext = normExt(pathOrExt);
    return ext == QLatin1String("wav") ||
           ext == QLatin1String("mp3") ||
           ext == QLatin1String("flac");
}

bool DecoderFactory::isHardwareSupported(const QString &pathOrExt) {
    QString ext = normExt(pathOrExt);
    return ext == QLatin1String("aac") ||
           ext == QLatin1String("m4a") ||
           ext == QLatin1String("mp4") ||
           ext == QLatin1String("wma") ||
           ext == QLatin1String("amr") ||
           ext == QLatin1String("mp3") ||
           ext == QLatin1String("wav");
}

AudioDecoder *DecoderFactory::createForFile(const QString &path) {
    QString ext = normExt(path);
    if (ext == QLatin1String("wav"))  return new WavDecoder();
    if (ext == QLatin1String("mp3"))  return new Mp3Decoder();
    if (ext == QLatin1String("flac")) return new FlacDecoder();
    return 0;
}

} // namespace cr
