#ifndef CRESCENDO_ANALYSIS_MOODANALYZER_H
#define CRESCENDO_ANALYSIS_MOODANALYZER_H

#include "analysis/Mood.h"
#include <QString>
#include <QVector>

namespace cr {

class AudioDecoder;

// Time-sliced mood analysis job.
//
// One step() decodes and analyses a small slice of audio (well under 100 ms on
// the target device) so the caller can drive it from a QTimer and keep the UI
// responsive and cancellable. No thread is used: worker threads are unreliable
// on this Qt/Symbian build (see DecodeWorker.h).
class MoodJob {
public:
    MoodJob();
    ~MoodJob();

    // Opens the file and prepares the sample windows. Returns false when the
    // file cannot be decoded.
    bool begin(const QString &path);
    void abort();

    bool isValid() const { return decoder_ != 0; }
    bool isDone() const { return done_; }
    int progress() const { return sliceDone_; }
    int progressMax() const { return sliceTotal_; }

    // Processes one slice. Returns false when the job is finished (either done
    // or failed); check isValid()/error().
    bool step();

    const MoodPoint &result() const { return out_; }
    QString error() const { return error_; }

private:
    void finish();
    void accumulate(const qint32 *stereo, int frames, int sliceInSegment);
    void computeSegmentBpm();
    void finalizeFeatures();

    AudioDecoder *decoder_;
    QString error_;
    MoodPoint out_;

    qint64 framesPerSlice_;
    qint64 totalFrames_;
    int sampleRate_;
    int segments_;
    int slicesPerSegment_;
    int sliceDone_;
    int sliceTotal_;

    qint32 *buf_;
    qint16 *buf16_;
    int bufFrames_;

    // accumulators
    double rmsSum_;
    double zcrSum_;
    double centSum_;
    int statCount_;
    QVector<double> envelope_;
    QVector<double> segBpms_;
    double envSum_;
    bool done_;

    // per segment current state
    int curSegment_;
    int curSliceInSegment_;
};

} // namespace cr

#endif // CRESCENDO_ANALYSIS_MOODANALYZER_H
