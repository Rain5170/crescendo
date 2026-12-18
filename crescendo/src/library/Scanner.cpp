#include "library/Scanner.h"
#include "library/LibraryIndex.h"
#include "library/TagReader.h"
#include "library/CoverCache.h"
#include "library/Cue.h"
#include "audio/AudioEngine.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/Settings.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileInfo>
#include <QSet>
#include <QTimer>

namespace cr {

static bool isAudioExtension(const QString &ext) {
    return ext == QLatin1String("mp3")  ||
           ext == QLatin1String("flac") ||
           ext == QLatin1String("wav")  ||
           ext == QLatin1String("m4a")  ||
           ext == QLatin1String("aac")  ||
           ext == QLatin1String("mp4")  ||
           ext == QLatin1String("wma")  ||
           ext == QLatin1String("amr");
}

static bool isExcludedDirName(const QString &name) {
    QString low = name.toLower();
    return low == QLatin1String("private") ||
           low == QLatin1String("sys") ||
           low == QLatin1String("resource") ||
           low == QLatin1String("system") ||
           low == QLatin1String("crescendo") ||
           low == QLatin1String("cities") ||
           low == QLatin1String("dcim") ||
           low == QLatin1String("garmin") ||
           low == QLatin1String("ovi") ||
           low == QLatin1String("images") ||
           low == QLatin1String("videos") ||
           low == QLatin1String("temp") ||
           low.startsWith(QLatin1Char('.'));
}

LibraryScanner::LibraryScanner(LibraryIndex *index, QObject *parent)
    : QObject(parent),
      index_(index),
      wholeCard_(false),
      cancelFlag_(0),
      scanning_(0),
      tick_(new QTimer(this)),
      nowSec_(0),
      total_(0),
      phase_(2),
      cueIdx_(0),
      audioIdx_(0) {
    tick_->setSingleShot(true);
    connect(tick_, SIGNAL(timeout()), this, SLOT(onTick()));
}

LibraryScanner::~LibraryScanner() {
    cancelFlag_ = 1;
    if (tick_) tick_->stop();
}

void LibraryScanner::startScan(const QStringList &roots, bool scanWholeCard) {
    if (isScanning()) return;
    roots_ = roots;
    wholeCard_ = scanWholeCard;
    cancelFlag_ = 0;
    scanning_ = 1;

    dirsToVisit_.clear();
    audioFiles_.clear();
    cueFiles_.clear();
    uniqueAudio_.clear();
    cueBackedAudio_.clear();
    folderCoverMemo_.clear();
    parsed_.clear();
    outTracks_.clear();
    lastProgressFile_.clear();
    cueIdx_ = 0;
    audioIdx_ = 0;
    total_ = 0;
    nowSec_ = 0;

    QStringList scanDirs = roots;
#ifdef __SYMBIAN32__
    if (scanWholeCard) {
        if (QDir(QLatin1String("E:/")).exists()) {
            scanDirs.clear();
            scanDirs << QLatin1String("E:/");
        }
    } else if (scanDirs.isEmpty() || (scanDirs.size() == 1 && scanDirs[0] == QLatin1String("E:/"))) {
        scanDirs = Paths::defaultMusicRoots();
    }
#else
    if (scanWholeCard) {
        if (QDir(QLatin1String("E:/")).exists() && !scanDirs.contains(QLatin1String("E:/"))) {
            scanDirs << QLatin1String("E:/");
        }
    }
#endif
    for (int i = 0; i < scanDirs.size(); ++i) dirsToVisit_ << scanDirs[i];
    Log::info(QString::fromLatin1("LibraryScanner: scan started (wholeCard=%1, roots=%2)")
                  .arg(scanWholeCard ? 1 : 0).arg(scanDirs.size()));

    // User-defined exclusions (spec 9.1). Compared as cleaned path prefixes so
    // "E:/podcasts" also covers everything below it.
    excludeDirs_.clear();
    QStringList ex = Settings::instance().scanExcludeDirs;
    for (int i = 0; i < ex.size(); ++i) {
        QString p = QDir::cleanPath(ex[i].trimmed());
        if (p.isEmpty() || p == QLatin1String(".")) continue;
        if (!p.endsWith(QLatin1Char('/'))) p += QLatin1Char('/');
        excludeDirs_ << p;
    }

    phase_ = 0;
    emit scanStarted();
    tick_->start(0);
}

void LibraryScanner::cancelScan() {
    cancelFlag_ = 1;
    Log::info(QLatin1String("LibraryScanner: cancel requested"));
}

void LibraryScanner::onTick() {
    if (scanning_ == 0) return;
    if (cancelFlag_ != 0) { finish(true); return; }

    QElapsedTimer budget;
    budget.start();
    try {
        // Keep each slice short (~20 ms) so the UI stays responsive and the
        // user can always press Cancel.
        while (budget.elapsed() < 20) {
            if (cancelFlag_ != 0) { finish(true); return; }
            if (phase_ == 0) stepCollect();
            else if (phase_ == 1) stepCue();
            else if (phase_ == 2) stepAudio();
            else { finish(false); return; }
            if (scanning_ == 0) return;
        }
    } catch (...) {
        Log::error(QLatin1String("LibraryScanner: exception during scan"));
        finish(true);
        return;
    }
    if (scanning_ != 0) {
        if (phase_ == 0) emit scanProgress(0, 0, lastProgressFile_);
        else             emit scanProgress(audioIdx_, total_, lastProgressFile_);
        // Yield longer when audio decode is competing for ARM11/microSD bandwidth.
        int delay = AudioEngine::audioStarved() ? 35 : 0;
        tick_->start(delay);
    }
}

void LibraryScanner::stepCollect() {
    if (dirsToVisit_.isEmpty()) {
        Log::info(QString::fromLatin1("LibraryScanner: collected %1 audio, %2 cue")
                      .arg(audioFiles_.size()).arg(cueFiles_.size()));
        QSet<QString> seen;
        uniqueAudio_.reserve(audioFiles_.size());
        for (int i = 0; i < audioFiles_.size(); ++i) {
            if (!seen.contains(audioFiles_[i])) {
                seen.insert(audioFiles_[i]);
                uniqueAudio_ << audioFiles_[i];
            }
        }
        total_ = uniqueAudio_.size();
        nowSec_ = QDateTime::currentDateTime().toTime_t();
        cueIdx_ = 0;
        audioIdx_ = 0;
        phase_ = 1;
        return;
    }

    QString dirPath = dirsToVisit_.takeLast();
    QDir d(dirPath);
    if (!d.exists()) return;

    QFileInfoList entries = d.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    for (int i = 0; i < entries.size(); ++i) {
        if (cancelFlag_ != 0) return;
        const QFileInfo &fi = entries[i];
        if (fi.isDir()) {
            if (isExcludedDirName(fi.fileName())) continue;
            QString abs = QDir::cleanPath(fi.absoluteFilePath());
            bool skip = false;
            QString probe = abs + QLatin1Char('/');
            for (int e = 0; e < excludeDirs_.size(); ++e) {
                if (probe.startsWith(excludeDirs_[e])) { skip = true; break; }
            }
            if (skip) continue;
            dirsToVisit_ << abs;
        } else {
            QString ext = fi.suffix().toLower();
            if (ext == QLatin1String("cue")) {
                cueFiles_ << QDir::cleanPath(fi.absoluteFilePath());
            } else if (isAudioExtension(ext)) {
                audioFiles_ << QDir::cleanPath(fi.absoluteFilePath());
            }
        }
    }
    lastProgressFile_ = QFileInfo(dirPath).fileName();
}

void LibraryScanner::stepCue() {
    if (cueIdx_ >= cueFiles_.size()) {
        audioIdx_ = 0;
        phase_ = 2;
        return;
    }
    const QString cuePath = cueFiles_[cueIdx_++];
    QVector<TrackInfo> split = CueParser::parseFile(cuePath);
    if (split.isEmpty()) return;

    TrackInfo parentMeta;
    QByteArray cov;
    if (!TagReader::readTrack(split[0].path, parentMeta, &cov)) return;

    if (parentMeta.durationMs > 0) {
        for (int k = 0; k < split.size(); ++k) {
            if (split[k].cueEndMs < 0 && parentMeta.durationMs > split[k].cueStartMs) {
                split[k].cueEndMs = parentMeta.durationMs;
                split[k].durationMs = split[k].cueEndMs - split[k].cueStartMs;
            }
        }
    }

    if (!cov.isEmpty()) {
        CoverCache::instance().ensureCachedFromBytes(split[0].albumKey, cov);
    } else if (!CoverCache::instance().hasDiskCache(split[0].albumKey)) {
        const QString &fp = split[0].folderPath;
        QHash<QString, QString>::const_iterator mit = folderCoverMemo_.constFind(fp);
        QString fc = (mit != folderCoverMemo_.constEnd()) ? mit.value() : TagReader::findFolderCover(fp);
        if (mit == folderCoverMemo_.constEnd()) folderCoverMemo_.insert(fp, fc);
        if (!fc.isEmpty()) CoverCache::instance().ensureCachedFromFile(split[0].albumKey, fc);
    }
    bool albumHasCov = CoverCache::instance().hasDiskCache(split[0].albumKey);
    for (int k = 0; k < split.size(); ++k) {
        split[k].sampleRate = parentMeta.sampleRate;
        split[k].channels = parentMeta.channels;
        split[k].bitsPerSample = parentMeta.bitsPerSample;
        split[k].bitrateKbps = parentMeta.bitrateKbps;
        split[k].codecName = parentMeta.codecName;
        split[k].addedSec = nowSec_;
        split[k].hasCover = albumHasCov;
        cueBackedAudio_.insert(split[k].path);
        parsed_.append(split[k]);
    }
}

void LibraryScanner::stepAudio() {
    if (audioIdx_ >= uniqueAudio_.size()) { finish(false); return; }

    int i = audioIdx_++;
    const QString p = uniqueAudio_[i];
    if (cueBackedAudio_.contains(p)) {
        lastProgressFile_ = QFileInfo(p).fileName();
        return;
    }

    QFileInfo fi(p);
    qint64 sz = fi.size();
    qint64 mt = fi.lastModified().toTime_t();

    int existingIdx = index_ ? index_->findTrack(p, 0) : -1;
    if (existingIdx >= 0) {
        const TrackInfo &ex = index_->trackAt(existingIdx);
        if (ex.fileSize == sz && ex.mtimeSec == mt) {
            parsed_.append(ex);
            lastProgressFile_ = fi.fileName();
            return;
        }
    }

    TrackInfo ti;
    QByteArray cov;
    if (TagReader::readTrack(p, ti, &cov)) {
        ti.addedSec = nowSec_;
        if (!cov.isEmpty()) {
            ti.hasCover = CoverCache::instance().ensureCachedFromBytes(ti.albumKey, cov);
        } else if (!CoverCache::instance().hasDiskCache(ti.albumKey)) {
            const QString &fp = ti.folderPath;
            QHash<QString, QString>::const_iterator mit = folderCoverMemo_.constFind(fp);
            QString fc = (mit != folderCoverMemo_.constEnd()) ? mit.value() : TagReader::findFolderCover(fp);
            if (mit == folderCoverMemo_.constEnd()) folderCoverMemo_.insert(fp, fc);
            if (!fc.isEmpty()) {
                ti.hasCover = CoverCache::instance().ensureCachedFromFile(ti.albumKey, fc);
            }
        } else {
            ti.hasCover = true;
        }
        parsed_.append(ti);
    }
    lastProgressFile_ = fi.fileName();
}

void LibraryScanner::finish(bool canceled) {
    if (tick_) tick_->stop();
    if (!canceled) {
        outTracks_ = parsed_;
    } else {
        outTracks_.clear();
    }
    folderCoverMemo_.clear();
    scanning_ = 0;
    Log::info(QString::fromLatin1("LibraryScanner: scan finished, count=%1, canceled=%2")
                  .arg(parsed_.size()).arg(canceled ? 1 : 0));
    emit scanFinished(canceled, parsed_.size());
}

bool LibraryScanner::wait(unsigned long time) {
    QElapsedTimer t;
    t.start();
    while (scanning_ != 0) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        if (time != 0xFFFFFFFFUL && (unsigned long)t.elapsed() > time) {
            return false;
        }
    }
    return true;
}

} // namespace cr
