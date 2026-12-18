#ifndef CRESCENDO_ANALYSIS_MOOD_H
#define CRESCENDO_ANALYSIS_MOOD_H

#include <QColor>   // QRgb
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>

namespace cr {

// One analysed track. Everything here is derived data: it lives in a single
// dependency file inside the app data folder, never inside the audio file.
struct MoodPoint {
    QString path;
    qint64 size;
    qint64 mtime;
    int valence;   // 0..1000, horizontal axis (mood), low -> high
    int arousal;   // 0..1000, vertical axis (tempo), low -> high
    int channel;   // 0..5, index into Mood::channelName()
    int colorRgb;  // QRgb extracted from the cover, 0 when unknown
    qint64 analyzedSec;

    MoodPoint() : size(0), mtime(0), valence(500), arousal(500), channel(2),
                  colorRgb(0), analyzedSec(0) {}
};

namespace Mood {

enum Channel {
    Energetic = 0,
    Upbeat,
    Lounge,
    Relax,
    Mellow,
    Emotional,
    ChannelCount
};

QString channelName(int channel);          // localised label
QRgb channelColor(int channel);            // stable legend colour
int channelFor(double valence, double arousal);   // 0..1 inputs
void eqPreset(int channel, int outGains[7]);      // dB, 7-band graphic EQ

} // namespace Mood

// Single dependency file: one record per line, tab separated. Appending a line
// is the only write path, so an interrupted write can only ever leave a
// truncated LAST line, which the loader rejects and ignores.
class MoodStore {
public:
    static MoodStore &instance();

    bool load();
    bool save();                 // atomic rewrite (tmp + rename)
    bool appendTo(const MoodPoint &p);  // append one record + flush

    const QVector<MoodPoint> &points() const { return points_; }
    int count() const { return points_.size(); }
    const MoodPoint *find(const QString &path) const;
    bool isFresh(const QString &path, qint64 size, qint64 mtime) const;
    void upsert(const MoodPoint &p);
    void clear();

private:
    MoodStore() : loadedSize_(-1), loadedMtime_(-1), loadedOk_(false) {}
    QVector<MoodPoint> points_;
    QHash<QString, int> index_;
    qint64 loadedSize_;
    qint64 loadedMtime_;
    bool loadedOk_;
};

} // namespace cr

#endif // CRESCENDO_ANALYSIS_MOOD_H
