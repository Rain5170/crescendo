#include "audio/NullSink.h"

namespace cr {

NullSink::NullSink(bool realtime, QObject *parent)
    : AudioOutputSink(parent),
      ring_(0), realtime_(realtime), playing_(false), prebuffered_(false),
      underruns_(0), curToken_(0), curElapsedFrames_(0), timer_(0) {
    timer_ = new QTimer(this);
    timer_->setInterval(realtime_ ? 23 : 1);
    connect(timer_, SIGNAL(timeout()), this, SLOT(onTick()));
}

NullSink::~NullSink() {
    close();
}

bool NullSink::open(PcmRing *ring, QString *) {
    ring_ = ring;
    prebuffered_ = false;
    underruns_ = 0;
    curToken_ = 0;
    curElapsedFrames_ = 0;
    return true;
}

void NullSink::close() {
    playing_ = false;
    prebuffered_ = false;
    timer_->stop();
}

void NullSink::start() {
    playing_ = true;
    prebuffered_ = false;
    timer_->start();
}

void NullSink::pause() {
    playing_ = false;
    timer_->stop();
}

void NullSink::resume() {
    playing_ = true;
    timer_->start();
}

int NullSink::drainStep(int frames) {
    if (!ring_ || frames <= 0) return 0;
    if (frames > 2048) frames = 2048;
    int tok = curToken_;
    qint64 el = curElapsedFrames_;
    int got = ring_->read(buf_, frames, &tok, &el);
    curToken_ = tok;
    curElapsedFrames_ = el;
    if (got > 0) {
        prebuffered_ = true;
    } else if (playing_ && prebuffered_ && !ring_->isEof()) {
        ++underruns_;
    }
    return got;
}

void NullSink::onTick() {
    if (!playing_) return;
    drainStep(1024);
}

} // namespace cr
