#include "analysis/MoodAnalyzer.h"
#include "audio/DecoderFactory.h"
#include "dsp/Fft.h"
#include "core/Log.h"

#include <QDateTime>
#include <QFileInfo>
#include <math.h>
#include <string.h>

namespace cr {

namespace {

// 4 windows x 1 s of audio per track keeps a whole library pass short enough
// to be usable on a 434 MHz ARM11 (roughly 0.7 s of work per track) while
// still sampling four different parts of the song.
const int kSegments = 4;
const int kSegmentSeconds = 1;
const int kSliceFrames = 8192;        // ~0.19 s at 44.1 kHz per step()
const int kEnvHop = 512;              // 96 hops/sec -> covers 55..200 BPM cleanly
const double kSilenceRms = 0.006;

// Positions of the sample windows, as a fraction of the track. The first and
// last 6% are avoided so a fade-in / fade-out cannot dominate the result.
const double kSegStart[kSegments] = { 0.10, 0.36, 0.62, 0.88 };

inline double clamp01(double v) { return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v); }

} // namespace

MoodJob::MoodJob()
    : decoder_(0), framesPerSlice_(0), totalFrames_(-1), sampleRate_(44100),
      segments_(kSegments), slicesPerSegment_(1), sliceDone_(0), sliceTotal_(0),
      buf_(0), buf16_(0), bufFrames_(0),
      rmsSum_(0), zcrSum_(0), centSum_(0), statCount_(0), envSum_(0),
      done_(false), curSegment_(0), curSliceInSegment_(0) {
    buf_ = new qint32[kSliceFrames * 2];
    buf16_ = new qint16[kSliceFrames * 2];
    memset(buf_, 0, sizeof(qint32) * kSliceFrames * 2);
    memset(buf16_, 0, sizeof(qint16) * kSliceFrames * 2);
    bufFrames_ = kSliceFrames;
}

MoodJob::~MoodJob() {
    abort();
    delete[] buf_;
    delete[] buf16_;
    buf_ = 0;
    buf16_ = 0;
}

bool MoodJob::begin(const QString &path) {
    abort();
    done_ = false;
    rmsSum_ = zcrSum_ = centSum_ = envSum_ = 0.0;
    statCount_ = 0;
    envelope_.clear();
    segBpms_.clear();
    error_.clear();
    out_ = MoodPoint();
    out_.path = path;

    QFileInfo fi(path);
    out_.size = fi.size();
    out_.mtime = fi.lastModified().toTime_t();

    decoder_ = DecoderFactory::createForFile(path);
    if (!decoder_) { error_ = QString::fromLatin1("unsupported"); return false; }
    QString err;
    if (!decoder_->open(path, &err)) {
        delete decoder_;
        decoder_ = 0;
        error_ = err;
        return false;
    }

    const AudioFormat &f = decoder_->format();
    sampleRate_ = f.sampleRate > 0 ? f.sampleRate : 44100;
    totalFrames_ = f.totalFrames;

    int segFrames = sampleRate_ * kSegmentSeconds;
    slicesPerSegment_ = (segFrames + kSliceFrames - 1) / kSliceFrames;
    sliceTotal_ = segments_ * slicesPerSegment_ * 1; // one slice per step
    sliceDone_ = 0;
    curSegment_ = 0;
    curSliceInSegment_ = 0;

    // The first segment is seeked to now; the rest are seeked when reached.
    if (totalFrames_ > 0) {
        qint64 start = (qint64)(totalFrames_ * kSegStart[0]);
        decoder_->seekToFrame(start);
    }
    return true;
}

void MoodJob::abort() {
    if (decoder_) {
        decoder_->close();
        delete decoder_;
        decoder_ = 0;
    }
}

void MoodJob::accumulate(const qint32 *stereo, int frames, int sliceInSegment) {
    if (frames <= 0) return;

    qint64 totalSq = 0;
    int zeroCross = 0;
    int prevSign = 0;

    int hopIdx = 0;
    while (hopIdx < frames) {
        int hopEnd = hopIdx + kEnvHop;
        if (hopEnd > frames) hopEnd = frames;
        int hopCount = hopEnd - hopIdx;
        qint64 hopSq = 0;
        for (int i = hopIdx; i < hopEnd; ++i) {
            int l = stereo[i * 2] >> 8;
            int r = stereo[i * 2 + 1] >> 8;
            if (l > 32767) l = 32767; else if (l < -32768) l = -32768;
            if (r > 32767) r = 32767; else if (r < -32768) r = -32768;
            hopSq += (qint64)l * (qint64)l;
            int sign = (l >= 0) ? 1 : -1;
            if (i > 0 && sign != prevSign) ++zeroCross;
            prevSign = sign;
            buf16_[i * 2] = (qint16)l;
            buf16_[i * 2 + 1] = (qint16)r;
        }
        totalSq += hopSq;
        if (hopCount == kEnvHop) {
            envelope_.append(sqrt((double)hopSq / (double)kEnvHop) / 32768.0);
        }
        hopIdx = hopEnd;
    }

    double rms = sqrt((double)totalSq / (double)frames) / 32768.0;
    envSum_ += rms;
    if (rms >= kSilenceRms) {
        rmsSum_ += rms;
        zcrSum_ += (double)zeroCross / (double)frames;
        ++statCount_;

        // Spectral centroid from the shared 256-point fixed-point FFT, reused
        // from the visualiser instead of a second FFT implementation.
        quint8 bands[FixedFft::Bands];
        double centSum = 0.0;
        int centN = 0;
        for (int w = 0; w + FixedFft::N <= frames; w += FixedFft::N) {
            FixedFft::computeBands(buf16_ + w * 2, FixedFft::N, bands);
            int num = 0, den = 0;
            for (int b = 0; b < FixedFft::Bands; ++b) {
                int v = bands[b];
                num += v * b;
                den += v;
            }
            if (den > 1) {
                centSum += ((double)num / (double)den) / (double)(FixedFft::Bands - 1);
                ++centN;
            }
        }
        if (centN > 0) centSum_ += centSum / (double)centN;
    }
    Q_UNUSED(sliceInSegment);
}

bool MoodJob::step() {
    if (!decoder_) return false;

    if (curSegment_ >= segments_) { finish(); return false; }

    int want = kSliceFrames;
    int got = decoder_->read(buf_, want);
    if (got <= 0) {
        // Ran out early (short file or seek overshoot): jump to the next
        // segment, or finish when nothing is left.
        ++curSegment_;
        curSliceInSegment_ = 0;
        if (curSegment_ >= segments_) { finish(); return false; }
        if (totalFrames_ > 0) {
            decoder_->seekToFrame((qint64)(totalFrames_ * kSegStart[curSegment_]));
        }
        ++sliceDone_;
        return true;
    }

    accumulate(buf_, got, curSliceInSegment_);
    ++sliceDone_;
    ++curSliceInSegment_;

    if (curSliceInSegment_ >= slicesPerSegment_) {
        computeSegmentBpm();
        envelope_.clear();
        ++curSegment_;
        curSliceInSegment_ = 0;
        if (curSegment_ < segments_) {
            if (totalFrames_ > 0) {
                decoder_->seekToFrame((qint64)(totalFrames_ * kSegStart[curSegment_]));
            }
        } else {
            finish();
            return false;
        }
    }
    return true;
}

// Tempo from the autocorrelation of one segment's energy envelope, covering
// roughly 65..200 BPM. Segments that are too quiet produce no estimate.
void MoodJob::computeSegmentBpm() {
    int n = envelope_.size();
    if (n <= 40) return;
    double mean = 0.0;
    for (int i = 0; i < n; ++i) mean += envelope_[i];
    mean /= (double)n;
    if (mean < kSilenceRms) return;

    int minLag = qMax(2, (int)(60.0 * sampleRate_ / (double)kEnvHop / 200.0));
    int maxLag = qMin(n / 2, (int)(60.0 * sampleRate_ / (double)kEnvHop / 65.0));
    if (maxLag <= minLag) return;

    double bestVal = -1e9;
    int bestLag = 0;
    for (int lag = minLag; lag <= maxLag; ++lag) {
        double acc = 0.0;
        for (int i = 0; i + lag < n; ++i) {
            acc += (envelope_[i] - mean) * (envelope_[i + lag] - mean);
        }
        acc /= (double)(n - lag);
        if (acc > bestVal) { bestVal = acc; bestLag = lag; }
    }
    if (bestLag > 0) {
        segBpms_.append(60.0 * (double)sampleRate_ / ((double)kEnvHop * (double)bestLag));
    }
}

void MoodJob::finalizeFeatures() {
    if (statCount_ <= 0) {
        // Nothing but silence: park the track in the middle of the map instead
        // of pretending it is "relaxing".
        out_.valence = 500;
        out_.arousal = 500;
        out_.channel = Mood::channelFor(0.5, 0.5);
        return;
    }

    double rms = rmsSum_ / (double)statCount_;
    double zcr = zcrSum_ / (double)statCount_;
    double cent = centSum_ / (double)statCount_;

    // Tempo: median of the per-segment estimates (robust against one segment
    // that happens to be a sustained pad or a drum fill).
    double bpm = 0.0;
    if (!segBpms_.isEmpty()) {
        QVector<double> s = segBpms_;
        for (int i = 1; i < s.size(); ++i) {
            double v = s[i];
            int j = i - 1;
            while (j >= 0 && s[j] > v) { s[j + 1] = s[j]; --j; }
            s[j + 1] = v;
        }
        bpm = s[s.size() / 2];
    }

    double bpmN = (bpm > 1.0) ? clamp01((bpm - 60.0) / 120.0) : 0.45;
    double rmsN = clamp01(rms / 0.30);
    double zcrN = clamp01(zcr / 0.25);
    double centN = clamp01(cent);

    double arousal = 0.60 * bpmN + 0.25 * rmsN + 0.15 * centN;
    double valence = 0.50 * centN + 0.30 * (1.0 - zcrN) + 0.20 * rmsN;

    out_.valence = qBound(0, (int)(valence * 1000.0), 1000);
    out_.arousal = qBound(0, (int)(arousal * 1000.0), 1000);
    out_.channel = Mood::channelFor(clamp01(valence), clamp01(arousal));
}

void MoodJob::finish() {
    if (done_) return;
    finalizeFeatures();
    done_ = true;
    abort();
}

} // namespace cr
