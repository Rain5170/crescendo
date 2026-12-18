#include "audio/DesktopAudioSink.h"
#include "platform/VolumeController.h"
#include <string.h>

#if !defined(__SYMBIAN32__) && defined(Q_OS_WIN)
#include <windows.h>
#include <mmsystem.h>
#endif

namespace cr {

DesktopAudioSink::DesktopAudioSink(QObject *parent)
    : AudioOutputSink(parent),
      ring_(0), playing_(false), underruns_(0),
      curToken_(0), curElapsedFrames_(0), timer_(0),
      hWaveOut_(0), headers_(0) {
    for (int i = 0; i < NumBuffers; ++i) {
        bufs_[i] = new qint16[BlockFrames * 2];
        inUse_[i] = false;
    }
    timer_ = new QTimer(this);
    timer_->setInterval(15);
    connect(timer_, SIGNAL(timeout()), this, SLOT(pump()));
}

DesktopAudioSink::~DesktopAudioSink() {
    close();
    for (int i = 0; i < NumBuffers; ++i) {
        delete[] bufs_[i];
        bufs_[i] = 0;
    }
}

bool DesktopAudioSink::open(PcmRing *ring, QString *errOut) {
    close();
    ring_ = ring;
#if !defined(__SYMBIAN32__) && defined(Q_OS_WIN)
    WAVEFORMATEX wf;
    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = 44100;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = 44100 * 4;

    HWAVEOUT hwo = 0;
    MMRESULT res = waveOutOpen(&hwo, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL);
    if (res != MMSYSERR_NOERROR || !hwo) {
        if (errOut) *errOut = QString::fromUtf8("Windows 音频输出打开失败");
        return false;
    }
    hWaveOut_ = hwo;
    WAVEHDR *hdrs = new WAVEHDR[NumBuffers];
    memset(hdrs, 0, sizeof(WAVEHDR) * NumBuffers);
    for (int i = 0; i < NumBuffers; ++i) {
        hdrs[i].lpData = reinterpret_cast<LPSTR>(bufs_[i]);
        hdrs[i].dwBufferLength = BlockFrames * 4;
        waveOutPrepareHeader(hwo, &hdrs[i], sizeof(WAVEHDR));
        inUse_[i] = false;
    }
    headers_ = hdrs;
    return true;
#else
    (void)errOut;
    return false;
#endif
}

void DesktopAudioSink::close() {
    playing_ = false;
    timer_->stop();
#if !defined(__SYMBIAN32__) && defined(Q_OS_WIN)
    if (hWaveOut_) {
        HWAVEOUT hwo = static_cast<HWAVEOUT>(hWaveOut_);
        waveOutReset(hwo);
        if (headers_) {
            WAVEHDR *hdrs = static_cast<WAVEHDR*>(headers_);
            for (int i = 0; i < NumBuffers; ++i) {
                waveOutUnprepareHeader(hwo, &hdrs[i], sizeof(WAVEHDR));
            }
            delete[] hdrs;
            headers_ = 0;
        }
        waveOutClose(hwo);
        hWaveOut_ = 0;
    }
#endif
}

void DesktopAudioSink::start() {
    if (!hWaveOut_) return;
    playing_ = true;
    pump();
    timer_->start();
}

void DesktopAudioSink::pause() {
    playing_ = false;
    timer_->stop();
#if !defined(__SYMBIAN32__) && defined(Q_OS_WIN)
    if (hWaveOut_) waveOutPause(static_cast<HWAVEOUT>(hWaveOut_));
#endif
}

void DesktopAudioSink::resume() {
    if (!hWaveOut_) return;
    playing_ = true;
#if !defined(__SYMBIAN32__) && defined(Q_OS_WIN)
    waveOutRestart(static_cast<HWAVEOUT>(hWaveOut_));
#endif
    pump();
    timer_->start();
}

void DesktopAudioSink::fillBuffer(int idx) {
    qint16 *dst = bufs_[idx];
    int token = curToken_;
    qint64 elapsed = curElapsedFrames_;
    int got = ring_ ? ring_->read(dst, BlockFrames, &token, &elapsed) : 0;
    curToken_ = token;
    curElapsedFrames_ = elapsed;

    if (got < BlockFrames) {
        if (got == 0 && playing_) ++underruns_;
        memset(dst + got * 2, 0, (size_t)(BlockFrames - got) * 2 * sizeof(qint16));
    }
    int q15 = VolumeController::instance().effectiveQ15();
    if (q15 <= 0) {
        memset(dst, 0, BlockFrames * 2 * sizeof(qint16));
    } else if (q15 < 32768) {
        int n = got * 2;
        for (int i = 0; i < n; ++i) {
            dst[i] = (qint16)(((qint32)dst[i] * q15) >> 15);
        }
    }
}

void DesktopAudioSink::pump() {
#if !defined(__SYMBIAN32__) && defined(Q_OS_WIN)
    if (!playing_ || !hWaveOut_ || !headers_) return;
    HWAVEOUT hwo = static_cast<HWAVEOUT>(hWaveOut_);
    WAVEHDR *hdrs = static_cast<WAVEHDR*>(headers_);
    for (int i = 0; i < NumBuffers; ++i) {
        if (!inUse_[i] || (hdrs[i].dwFlags & WHDR_DONE)) {
            fillBuffer(i);
            inUse_[i] = true;
            waveOutWrite(hwo, &hdrs[i], sizeof(WAVEHDR));
        }
    }
#endif
}

} // namespace cr
