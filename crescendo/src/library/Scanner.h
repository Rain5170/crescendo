#ifndef CRESCENDO_LIBRARY_SCANNER_H
#define CRESCENDO_LIBRARY_SCANNER_H

#include <QAtomicInt>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QVector>
#include "library/Track.h"

class QTimer;

namespace cr {

class LibraryIndex;

// Incremental, main-thread scanner.
//
// The scan is split into tiny slices driven by a zero-delay QTimer so the
// UI keeps breathing and Cancel is honoured between slices.  This avoids
// QThread on Symbian, where a worker thread that touches the file server
// proved unreliable (the scan appeared stuck at "(0/0)" and Cancel was
// ignored, leaving isScanning() == true forever).
class LibraryScanner : public QObject {
    Q_OBJECT
public:
    explicit LibraryScanner(LibraryIndex *index, QObject *parent = 0);
    ~LibraryScanner();

    void startScan(const QStringList &roots, bool scanWholeCard);
    void cancelScan();
    bool isScanning() const { return scanning_ != 0; }

    // Compatibility helper used by the soak mode / unit tests: pumps the
    // event loop until the scan ends or the timeout expires.
    bool wait(unsigned long time = 0xFFFFFFFFUL);

    const QVector<TrackInfo> &results() const { return outTracks_; }

signals:
    void scanProgress(int scanned, int total, const QString &currentFile);
    void scanStarted();
    void scanFinished(bool canceled, int trackCount);

private slots:
    void onTick();

private:
    void stepCollect();
    void stepCue();
    void stepAudio();
    void finish(bool canceled);

    LibraryIndex *index_;
    QStringList roots_;
    QStringList excludeDirs_;
    bool wholeCard_;
    QAtomicInt cancelFlag_;
    QAtomicInt scanning_;

    QTimer *tick_;
    QStringList dirsToVisit_;
    QStringList audioFiles_;
    QStringList cueFiles_;
    QStringList uniqueAudio_;
    QSet<QString> cueBackedAudio_;
    QHash<QString, QString> folderCoverMemo_;
    QVector<TrackInfo> parsed_;
    QVector<TrackInfo> outTracks_;
    qint64 nowSec_;
    int total_;
    int phase_;   // 0=collect, 1=cue, 2=audio
    int cueIdx_;
    int audioIdx_;
    QString lastProgressFile_;
};

} // namespace cr

#endif // CRESCENDO_LIBRARY_SCANNER_H
