#include "analysis/Mood.h"
#include "core/Log.h"
#include "core/Paths.h"

#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QTextStream>

namespace cr {

namespace {

struct ChannelInfo {
    const char *id;
    double v;      // centroid on the valence axis (0..1)
    double a;      // centroid on the arousal axis (0..1)
    QRgb color;
    int eq[7];
};

// Six channels aligned with the SensMe vocabulary. Positions are the channel
// centroids used for nearest-neighbour classification; the EQ curves are the
// "tendency" described in the spec, expressed in dB on the 7-band graphic EQ.
const ChannelInfo kChannels[Mood::ChannelCount] = {
    { "energetic", 0.74, 0.84, qRgb(0xE8, 0x4C, 0x3D), {  6,  5,  2,  0,  1,  3,  4 } },
    { "upbeat",    0.66, 0.60, qRgb(0xE8, 0x9B, 0x2E), {  4,  3,  1,  0,  1,  2,  3 } },
    { "lounge",    0.50, 0.44, qRgb(0x8E, 0x7C, 0xC3), {  1,  1,  1,  1,  0, -1, -2 } },
    { "relax",     0.62, 0.20, qRgb(0x3F, 0xB6, 0x8F), { -1,  0,  1,  2,  1,  0, -2 } },
    { "mellow",    0.38, 0.30, qRgb(0x6F, 0x8F, 0xC9), {  1,  2,  2,  1,  0, -1, -3 } },
    { "emotional", 0.25, 0.45, qRgb(0xC9, 0x6F, 0x8F), { -2,  0,  1,  3,  2,  0, -2 } }
};

} // namespace

namespace Mood {

QString channelName(int channel) {
    if (channel < 0 || channel >= ChannelCount) channel = Upbeat;
    // Called from paint loops (legend + info card). Cache the decoded QStrings
    // once instead of re-decoding UTF-8 and allocating on every call.
    static const char *const kNames[ChannelCount] = {
        "活力 Energetic",
        "明快 Upbeat",
        "闲适 Lounge",
        "放松 Relax",
        "柔和 Mellow",
        "感伤 Emotional"
    };
    static QString cache[ChannelCount];
    static bool ready[ChannelCount] = { false, false, false, false, false, false };
    if (!ready[channel]) {
        cache[channel] = QString::fromUtf8(kNames[channel]);
        ready[channel] = true;
    }
    return cache[channel];
}

QRgb channelColor(int channel) {
    if (channel < 0 || channel >= ChannelCount) return kChannels[Upbeat].color;
    return kChannels[channel].color;
}

int channelFor(double valence, double arousal) {
    int best = Upbeat;
    double bestD = 1e9;
    for (int i = 0; i < ChannelCount; ++i) {
        double dv = valence - kChannels[i].v;
        double da = arousal - kChannels[i].a;
        double d = dv * dv + da * da;
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void eqPreset(int channel, int outGains[7]) {
    if (channel < 0 || channel >= ChannelCount) channel = Upbeat;
    for (int i = 0; i < 7; ++i) outGains[i] = kChannels[channel].eq[i];
}

} // namespace Mood

MoodStore &MoodStore::instance() {
    static MoodStore s;
    return s;
}

static QString storePath() {
    return Paths::dataDir() + QLatin1String("/analysis.dat");
}

bool MoodStore::load() {
    QString path = storePath();
    QFileInfo fi(path);
    if (!fi.exists()) {
        points_.clear();
        index_.clear();
        loadedSize_ = -1;
        loadedMtime_ = -1;
        loadedOk_ = false;
        return false;
    }
    qint64 sz = fi.size();
    qint64 mt = (qint64)fi.lastModified().toTime_t();
    if (loadedOk_ && loadedSize_ == sz && loadedMtime_ == mt && !points_.isEmpty()) {
        return true;
    }

    points_.clear();
    index_.clear();

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;

    QTextStream in(&f);
    in.setCodec("UTF-8");
    int skipped = 0;
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (line.isEmpty()) continue;
        if (line.startsWith(QLatin1String("#"))) continue;
        QStringList p = line.split(QLatin1Char('\t'));
        if (p.size() < 7) { ++skipped; continue; }
        bool ok = true;
        MoodPoint m;
        m.path = p[0];
        m.size = p[1].toLongLong(&ok);       if (!ok) { ++skipped; continue; }
        m.mtime = p[2].toLongLong(&ok);      if (!ok) { ++skipped; continue; }
        m.valence = p[3].toInt(&ok);         if (!ok) { ++skipped; continue; }
        m.arousal = p[4].toInt(&ok);         if (!ok) { ++skipped; continue; }
        m.channel = p[5].toInt(&ok);         if (!ok) { ++skipped; continue; }
        m.colorRgb = p[6].toUInt(&ok);       if (!ok) { ++skipped; continue; }
        if (p.size() > 7) m.analyzedSec = p[7].toLongLong();
        m.valence = qBound(0, m.valence, 1000);
        m.arousal = qBound(0, m.arousal, 1000);
        if (m.channel < 0 || m.channel >= Mood::ChannelCount) m.channel = Mood::Upbeat;
        if (m.path.isEmpty()) { ++skipped; continue; }
        // Later records win: an append-only file can contain an older record
        // for the same path.
        int existing = index_.value(m.path, -1);
        if (existing >= 0) points_[existing] = m;
        else { index_.insert(m.path, points_.size()); points_.append(m); }
    }
    f.close();
    loadedSize_ = sz;
    loadedMtime_ = mt;
    loadedOk_ = true;
    Log::info(QString::fromLatin1("MoodStore: loaded %1 records (%2 skipped)")
                  .arg(points_.size()).arg(skipped));
    return true;
}

bool MoodStore::save() {
    QString path = storePath();
    QString tmp = path + QLatin1String(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    {
        QTextStream out(&f);
        out.setCodec("UTF-8");
        out << "# crescendo mood analysis v1 - generated data, safe to delete\n";
        for (int i = 0; i < points_.size(); ++i) {
            const MoodPoint &m = points_[i];
            out << m.path << '\t' << m.size << '\t' << m.mtime << '\t'
                << m.valence << '\t' << m.arousal << '\t' << m.channel << '\t'
                << (uint)m.colorRgb << '\t' << m.analyzedSec << '\n';
        }
        out.flush();
    }
    f.flush();
    f.close();
    QFile::remove(path);
    if (!QFile::rename(tmp, path)) {
        Log::warn(QLatin1String("MoodStore: could not replace analysis file"));
        QFile::remove(tmp);
        return false;
    }
    QFileInfo fi(path);
    loadedSize_ = fi.size();
    loadedMtime_ = (qint64)fi.lastModified().toTime_t();
    loadedOk_ = true;
    return true;
}

bool MoodStore::appendTo(const MoodPoint &p) {
    QString path = storePath();
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append)) return false;
    {
        QTextStream out(&f);
        out.setCodec("UTF-8");
        out << p.path << '\t' << p.size << '\t' << p.mtime << '\t'
            << p.valence << '\t' << p.arousal << '\t' << p.channel << '\t'
            << (uint)p.colorRgb << '\t' << p.analyzedSec << '\n';
        out.flush();
    }
    f.flush();
    f.close();
    upsert(p);
    QFileInfo fi(path);
    loadedSize_ = fi.size();
    loadedMtime_ = (qint64)fi.lastModified().toTime_t();
    loadedOk_ = true;
    return true;
}

const MoodPoint *MoodStore::find(const QString &path) const {
    int i = index_.value(path, -1);
    if (i < 0) return 0;
    return &points_[i];
}

bool MoodStore::isFresh(const QString &path, qint64 size, qint64 mtime) const {
    const MoodPoint *p = find(path);
    return p && p->size == size && p->mtime == mtime;
}

void MoodStore::upsert(const MoodPoint &p) {
    int i = index_.value(p.path, -1);
    if (i >= 0) { points_[i] = p; return; }
    index_.insert(p.path, points_.size());
    points_.append(p);
}

void MoodStore::clear() {
    points_.clear();
    index_.clear();
    QFile::remove(storePath());
    loadedSize_ = -1;
    loadedMtime_ = -1;
    loadedOk_ = false;
}

} // namespace cr
