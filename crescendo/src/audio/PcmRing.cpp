#include "audio/PcmRing.h"
#include <string.h>

namespace cr {

PcmRing::PcmRing()
    : head_(0), tail_(0), count_(0), writtenFrames_(0), readFrames_(0),
      activeToken_(0), activeStartStreamFrame_(0),
      peakL_(0), peakR_(0), peaksEnabled_(0), eof_(0) {
    buf_ = new qint16[CapacityFrames * 2];
    memset(buf_, 0, CapacityFrames * 2 * sizeof(qint16));
}

PcmRing::~PcmRing() {
    delete[] buf_;
}

void PcmRing::clear() {
    QMutexLocker lk(&mutex_);
    head_ = tail_ = count_ = 0;
    markers_.clear();
    peakL_ = peakR_ = 0;
    eof_ = 0;
}

int PcmRing::availableRead() const {
    QMutexLocker lk(&mutex_);
    return count_;
}

int PcmRing::availableWrite() const {
    QMutexLocker lk(&mutex_);
    return CapacityFrames - count_;
}

int PcmRing::write(const qint16 *interleavedStereo, int frames) {
    if (!interleavedStereo || frames <= 0) return 0;
    eof_ = 0;
    QMutexLocker lk(&mutex_);
    int space = CapacityFrames - count_;
    int n = qMin(frames, space);
    if (n <= 0) return 0;

    int first = qMin(n, CapacityFrames - head_);
    memcpy(buf_ + head_ * 2, interleavedStereo, (size_t)first * 2 * sizeof(qint16));
    int second = n - first;
    if (second > 0) {
        memcpy(buf_, interleavedStereo + first * 2, (size_t)second * 2 * sizeof(qint16));
    }
    head_ = (head_ + n) % CapacityFrames;
    count_ += n;
    writtenFrames_ += n;
    return n;
}

void PcmRing::pushMarker(const TrackMarker &m) {
    QMutexLocker lk(&mutex_);
    TrackMarker copy = m;
    copy.streamFrame = writtenFrames_;
    markers_.append(copy);
}

int PcmRing::read(qint16 *outStereo, int frames, int *outToken, qint64 *outTrackElapsedOutFrames) {
    if (!outStereo || frames <= 0) return 0;
    QMutexLocker lk(&mutex_);
    int n = qMin(frames, count_);
    if (n > 0) {
        int first = qMin(n, CapacityFrames - tail_);
        memcpy(outStereo, buf_ + tail_ * 2, (size_t)first * 2 * sizeof(qint16));
        int second = n - first;
        if (second > 0) {
            memcpy(outStereo + first * 2, buf_, (size_t)second * 2 * sizeof(qint16));
        }
        tail_ = (tail_ + n) % CapacityFrames;
        count_ -= n;
        readFrames_ += n;

        // Running peak for the standby level meters (only when IdleOverlay visible).
        if (peaksEnabled_ != 0) {
            const qint16 *pk = outStereo;
            for (int i = 0; i < n; ++i) {
                int l = pk[0] < 0 ? -pk[0] : pk[0];
                int r = pk[1] < 0 ? -pk[1] : pk[1];
                if (l > peakL_) peakL_ = l;
                if (r > peakR_) peakR_ = r;
                pk += 2;
            }
        }
    }

    while (!markers_.isEmpty() && readFrames_ >= markers_.first().streamFrame) {
        activeToken_ = markers_.first().token;
        activeStartStreamFrame_ = markers_.first().streamFrame;
        markers_.remove(0);
    }

    if (outToken) *outToken = activeToken_;
    if (outTrackElapsedOutFrames) {
        qint64 e = readFrames_ - activeStartStreamFrame_;
        *outTrackElapsedOutFrames = e > 0 ? e : 0;
    }
    return n;
}

void PcmRing::takeRecentPeaks(int *peakLeft, int *peakRight) {
    QMutexLocker lk(&mutex_);
    // -32768..32767 -> 0..255
    int l = peakL_ >> 7;
    int r = peakR_ >> 7;
    if (l > 255) l = 255;
    if (r > 255) r = 255;
    if (peakLeft) *peakLeft = l;
    if (peakRight) *peakRight = r;
    peakL_ = 0;
    peakR_ = 0;
}

int PcmRing::copySpectrumSnapshot(qint16 *out512Stereo) const {
    (void)out512Stereo;
    return 0;
}

qint64 PcmRing::totalWrittenFrames() const {
    QMutexLocker lk(&mutex_);
    return writtenFrames_;
}

qint64 PcmRing::totalReadFrames() const {
    QMutexLocker lk(&mutex_);
    return readFrames_;
}

} // namespace cr
