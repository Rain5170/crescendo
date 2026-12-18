#ifndef CRESCENDO_AUDIO_DECODERFACTORY_H
#define CRESCENDO_AUDIO_DECODERFACTORY_H

#include "audio/Decoder.h"
#include <QString>

namespace cr {

class DecoderFactory {
public:
    static bool isSoftwareSupported(const QString &pathOrExt);
    static bool isHardwareSupported(const QString &pathOrExt);
    static AudioDecoder *createForFile(const QString &path);
};

} // namespace cr

#endif // CRESCENDO_AUDIO_DECODERFACTORY_H
