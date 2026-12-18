#ifndef CRESCENDO_LIBRARY_TRACK_H
#define CRESCENDO_LIBRARY_TRACK_H

#include <QString>
#include <QtGlobal>
#include "dsp/ReplayGain.h"

namespace cr {

struct TrackInfo {
    int id;
    QString path;
    QString fileName;
    QString folderPath;
    QString title;
    QString artist;
    QString album;
    QString albumArtist;
    QString genre;
    int year;
    int trackNumber;

    qint64 durationMs;
    int sampleRate;
    int channels;
    int bitsPerSample;
    int bitrateKbps;
    bool isVbr;
    QString codecName;

    qint64 fileSize;
    qint64 mtimeSec;
    qint64 addedSec;

    int playCount;
    qint64 lastPlayedSec;
    bool favorite;

    QString albumKey;
    bool hasCover;
    bool isCue;
    qint64 cueStartMs;
    qint64 cueEndMs;

    ReplayGainInfo replayGain;

    TrackInfo()
        : id(0), year(0), trackNumber(0),
          durationMs(-1), sampleRate(44100), channels(2), bitsPerSample(16),
          bitrateKbps(0), isVbr(false),
          fileSize(0), mtimeSec(0), addedSec(0),
          playCount(0), lastPlayedSec(0), favorite(false),
          hasCover(false), isCue(false), cueStartMs(0), cueEndMs(-1) {}

    QString displayTitle() const { return title.isEmpty() ? fileName : title; }
    QString displayArtist() const { return artist; }
    QString displayAlbum() const { return album; }
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_TRACK_H
