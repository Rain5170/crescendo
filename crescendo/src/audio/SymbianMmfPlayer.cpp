#include "audio/SymbianMmfPlayer.h"
#include "platform/VolumeController.h"
#include "core/Log.h"
#include <QDir>

namespace cr {

SymbianMmfPlayer::SymbianMmfPlayer(QObject *parent)
    : QObject(parent),
      ready_(false),
      playing_(false),
      playPending_(false),
      durationMs_(-1),
      lastPosMs_(0)
#ifdef __SYMBIAN32__
      , player_(0)
#endif
{
}

SymbianMmfPlayer::~SymbianMmfPlayer() {
    close();
}

bool SymbianMmfPlayer::open(const QString &path, QString *errOut) {
    close();
#ifdef __SYMBIAN32__
    QString nativePath = QDir::toNativeSeparators(path);
    TPtrC16 symPath((const TUint16*)nativePath.utf16(), nativePath.length());
    TRAPD(err, {
        player_ = CMdaAudioPlayerUtility::NewFilePlayerL(symPath, *this);
    });
    if (err != KErrNone || !player_) {
        if (errOut) *errOut = QString::fromUtf8("系统解码器无法打开文件");
        Log::warn(QString::fromLatin1("SymbianMmfPlayer open failed err=%1").arg(err));
        return false;
    }
    VolumeController::instance().registerSink(&SymbianMmfPlayer::onVolumeHook, this);
    return true;
#else
    (void)path;
    if (errOut) *errOut = QString::fromUtf8("非 Symbian 环境不支持 MMF 硬件解码");
    return false;
#endif
}

void SymbianMmfPlayer::close() {
    VolumeController::instance().unregisterSink(this);
    ready_ = false;
    playing_ = false;
    playPending_ = false;
    durationMs_ = -1;
    lastPosMs_ = 0;
#ifdef __SYMBIAN32__
    if (player_) {
        player_->Stop();
        player_->Close();
        delete player_;
        player_ = 0;
    }
#endif
}

void SymbianMmfPlayer::play() {
#ifdef __SYMBIAN32__
    if (!player_) return;
    if (!ready_) {
        playPending_ = true;
        return;
    }
    applyVolume();
    player_->Play();
    playing_ = true;
#endif
}

void SymbianMmfPlayer::pause() {
    playPending_ = false;
    playing_ = false;
#ifdef __SYMBIAN32__
    if (player_ && ready_) {
        TTimeIntervalMicroSeconds pos(0);
        if (player_->GetPosition(pos) == KErrNone) {
            lastPosMs_ = pos.Int64() / 1000LL;
        }
        player_->Pause();
    }
#endif
}

void SymbianMmfPlayer::stop() {
    playPending_ = false;
    playing_ = false;
    lastPosMs_ = 0;
#ifdef __SYMBIAN32__
    if (player_ && ready_) {
        player_->Stop();
    }
#endif
}

bool SymbianMmfPlayer::seekToMs(qint64 ms) {
    if (ms < 0) ms = 0;
    lastPosMs_ = ms;
#ifdef __SYMBIAN32__
    if (player_ && ready_) {
        player_->SetPosition(TTimeIntervalMicroSeconds(ms * 1000LL));
        return true;
    }
#endif
    return false;
}

qint64 SymbianMmfPlayer::positionMs() const {
#ifdef __SYMBIAN32__
    if (player_ && ready_ && playing_) {
        TTimeIntervalMicroSeconds pos(0);
        if (player_->GetPosition(pos) == KErrNone) {
            return pos.Int64() / 1000LL;
        }
    }
#endif
    return lastPosMs_;
}

void SymbianMmfPlayer::onVolumeHook(void *ctx) {
    SymbianMmfPlayer *self = static_cast<SymbianMmfPlayer*>(ctx);
    if (self) self->applyVolume();
}

void SymbianMmfPlayer::applyVolume() {
#ifdef __SYMBIAN32__
    if (!player_ || !ready_) return;
    VolumeController &vc = VolumeController::instance();
    int maxHw = player_->MaxVolume();
    int hw = 0;
    if (!vc.isMuted() && vc.level() > 0 && vc.fadeQ15() > 0) {
        double scaled = (double)vc.level() * ((double)vc.fadeQ15() / 32768.0);
        hw = (int)(scaled * (double)maxHw / 100.0 + 0.5);
        if (hw < 1 && vc.level() > 0) hw = 1;
        if (hw > maxHw) hw = maxHw;
    }
    player_->SetVolume(hw);
#endif
}

#ifdef __SYMBIAN32__
void SymbianMmfPlayer::MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds &aDuration) {
    if (aError != KErrNone) {
        ready_ = false;
        playing_ = false;
        playPending_ = false;
        Log::warn(QString::fromLatin1("MapcInitComplete err=%1").arg(aError));
        emit errorOccurred(QString::fromUtf8("系统解码器初始化失败"));
        return;
    }
    ready_ = true;
    durationMs_ = aDuration.Int64() / 1000LL;
    applyVolume();
    emit initialized(durationMs_);
    if (playPending_) {
        playPending_ = false;
        play();
    }
}

void SymbianMmfPlayer::MapcPlayComplete(TInt aError) {
    playing_ = false;
    if (aError == KErrNone) {
        lastPosMs_ = durationMs_ > 0 ? durationMs_ : 0;
        emit finished();
    } else if (aError == KErrInUse || aError == KErrDied || aError == KErrAccessDenied) {
        emit interrupted();
    } else {
        Log::warn(QString::fromLatin1("MapcPlayComplete err=%1").arg(aError));
        emit errorOccurred(QString::fromUtf8("系统解码播放中断"));
    }
}
#endif

} // namespace cr
