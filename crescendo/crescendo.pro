# crescendo.pro - Crescendo v2 for Nokia 5800 XM (Qt 4.7.3 Symbian^1) and Desktop Qt 4.8

QT += core gui
TARGET = Crescendo
TEMPLATE = app

INCLUDEPATH += \
    $$PWD/src \
    $$PWD/../third_party/libmad \
    $$PWD/../third_party/dr_flac \
    $$PWD/../third_party/speexdsp

DEFINES += \
    OPT_ACCURACY \
    SIZEOF_INT=4 \
    SIZEOF_LONG=4 \
    SIZEOF_LONG_LONG=8 \
    HAVE_LIMITS_H \
    NDEBUG \
    FIXED_POINT \
    OUTSIDE_SPEEX \
    RANDOM_PREFIX=cr_spx \
    EXPORT=

HEADERS += \
    src/core/Log.h \
    src/core/Paths.h \
    src/core/Settings.h \
    src/core/AppStrings.h \
    src/core/Session.h \
    src/analysis/Mood.h \
    src/analysis/MoodAnalyzer.h \
    src/platform/VolumeController.h \
    src/platform/VolumeKeys.h \
    src/platform/Vibra.h \
    src/platform/Orientation.h \
    src/platform/CallMonitor.h \
    src/platform/PerfProbe.h \
    src/dsp/Fixed.h \
    src/dsp/ReplayGain.h \
    src/dsp/Biquad.h \
    src/dsp/GraphicEq.h \
    src/dsp/ParametricEq.h \
    src/dsp/Calibration.h \
    src/dsp/Dre.h \
    src/dsp/Hrtf.h \
    src/dsp/Presets.h \
    src/dsp/Limiter.h \
    src/dsp/Fft.h \
    src/dsp/DspChain.h \
    src/audio/Decoder.h \
    src/audio/LameTag.h \
    src/audio/WavDecoder.h \
    src/audio/FlacDecoder.h \
    src/audio/Mp3Decoder.h \
    src/audio/DecoderFactory.h \
    src/audio/Resampler.h \
    src/audio/PcmRing.h \
    src/audio/Output.h \
    src/audio/SymbianStreamOutput.h \
    src/audio/SymbianMmfPlayer.h \
    src/audio/DesktopAudioSink.h \
    src/audio/NullSink.h \
    src/audio/DecodeWorker.h \
    src/audio/AudioEngine.h \
    src/library/Track.h \
    src/library/TextDecode.h \
    src/library/TagReader.h \
    src/library/Cue.h \
    src/library/Lrc.h \
    src/library/M3u.h \
    src/library/CoverCache.h \
    src/library/LibraryIndex.h \
    src/library/Scanner.h \
    src/ui/Scale.h \
    src/ui/Theme.h \
    src/ui/Icons.h \
    src/ui/Placeholder.h \
    src/ui/ShotTour.h \
    src/ui/AppController.h \
    src/ui/widgets/Page.h \
    src/ui/widgets/TopBar.h \
    src/ui/widgets/NavStack.h \
    src/ui/widgets/MiniPlayer.h \
    src/ui/widgets/VolumeOverlay.h \
    src/ui/widgets/Toast.h \
    src/ui/widgets/TouchList.h \
    src/ui/widgets/TabStrip.h \
    src/ui/widgets/Slider.h \
    src/ui/widgets/Switch.h \
    src/ui/widgets/Chips.h \
    src/ui/widgets/ScrollBox.h \
    src/ui/widgets/ContextMenu.h \
    src/ui/widgets/ModalDialog.h \
    src/ui/widgets/PocketLock.h \
    src/ui/widgets/IdleOverlay.h \
    src/ui/widgets/AppShell.h \
    src/ui/pages/HomePage.h \
    src/ui/pages/LibraryPage.h \
    src/ui/pages/TrackCollectionPage.h \
    src/ui/pages/BucketListPage.h \
    src/ui/pages/NowPlayingPage.h \
    src/ui/pages/QueuePage.h \
    src/ui/pages/EffectsDrawer.h \
    src/ui/pages/SearchPage.h \
    src/ui/pages/CoverFlowPage.h \
    src/ui/pages/SettingsPage.h \
    src/ui/pages/MoodMapPage.h \
    src/ui/pages/AnalyzePage.h

SOURCES += \
    src/main.cpp \
    src/core/Log.cpp \
    src/core/Paths.cpp \
    src/core/Settings.cpp \
    src/core/AppStrings.cpp \
    src/core/Session.cpp \
    src/analysis/Mood.cpp \
    src/analysis/MoodAnalyzer.cpp \
    src/platform/VolumeController.cpp \
    src/platform/VolumeKeys.cpp \
    src/platform/Vibra.cpp \
    src/platform/Orientation.cpp \
    src/platform/CallMonitor.cpp \
    src/platform/PerfProbe.cpp \
    src/dsp/ReplayGain.cpp \
    src/dsp/Biquad.cpp \
    src/dsp/GraphicEq.cpp \
    src/dsp/ParametricEq.cpp \
    src/dsp/Calibration.cpp \
    src/dsp/Dre.cpp \
    src/dsp/Hrtf.cpp \
    src/dsp/Presets.cpp \
    src/dsp/Limiter.cpp \
    src/dsp/Fft.cpp \
    src/dsp/DspChain.cpp \
    src/audio/LameTag.cpp \
    src/audio/WavDecoder.cpp \
    src/audio/FlacDecoder.cpp \
    src/audio/Mp3Decoder.cpp \
    src/audio/DecoderFactory.cpp \
    src/audio/Resampler.cpp \
    src/audio/PcmRing.cpp \
    src/audio/SymbianStreamOutput.cpp \
    src/audio/SymbianMmfPlayer.cpp \
    src/audio/DesktopAudioSink.cpp \
    src/audio/NullSink.cpp \
    src/audio/DecodeWorker.cpp \
    src/audio/AudioEngine.cpp \
    src/library/TextDecode.cpp \
    src/library/TagReader.cpp \
    src/library/Cue.cpp \
    src/library/Lrc.cpp \
    src/library/M3u.cpp \
    src/library/CoverCache.cpp \
    src/library/LibraryIndex.cpp \
    src/library/Scanner.cpp \
    src/ui/Scale.cpp \
    src/ui/Theme.cpp \
    src/ui/Icons.cpp \
    src/ui/Placeholder.cpp \
    src/ui/ShotTour.cpp \
    src/ui/AppController.cpp \
    src/ui/widgets/Page.cpp \
    src/ui/widgets/TopBar.cpp \
    src/ui/widgets/NavStack.cpp \
    src/ui/widgets/MiniPlayer.cpp \
    src/ui/widgets/VolumeOverlay.cpp \
    src/ui/widgets/Toast.cpp \
    src/ui/widgets/TouchList.cpp \
    src/ui/widgets/TabStrip.cpp \
    src/ui/widgets/Slider.cpp \
    src/ui/widgets/Switch.cpp \
    src/ui/widgets/Chips.cpp \
    src/ui/widgets/ScrollBox.cpp \
    src/ui/widgets/ContextMenu.cpp \
    src/ui/widgets/ModalDialog.cpp \
    src/ui/widgets/PocketLock.cpp \
    src/ui/widgets/IdleOverlay.cpp \
    src/ui/widgets/AppShell.cpp \
    src/ui/pages/HomePage.cpp \
    src/ui/pages/LibraryPage.cpp \
    src/ui/pages/TrackCollectionPage.cpp \
    src/ui/pages/BucketListPage.cpp \
    src/ui/pages/NowPlayingPage.cpp \
    src/ui/pages/QueuePage.cpp \
    src/ui/pages/EffectsDrawer.cpp \
    src/ui/pages/SearchPage.cpp \
    src/ui/pages/CoverFlowPage.cpp \
    src/ui/pages/SettingsPage.cpp \
    src/ui/pages/MoodMapPage.cpp \
    src/ui/pages/AnalyzePage.cpp \
    ../third_party/libmad/bit.c \
    ../third_party/libmad/fixed.c \
    ../third_party/libmad/frame.c \
    ../third_party/libmad/huffman.c \
    ../third_party/libmad/layer12.c \
    ../third_party/libmad/layer3.c \
    ../third_party/libmad/stream.c \
    ../third_party/libmad/synth.c \
    ../third_party/libmad/timer.c \
    ../third_party/libmad/version.c \
    ../third_party/speexdsp/resample.c

symbian {
    TARGET.UID3 = 0xE000A7B1
    VERSION = 2.1.0

    DEFINES += \
        FPM_ARM \
        ASO_INTERLEAVE1 \
        ASO_ZEROCHECK \
        ARM5E_ASM

    TARGET.CAPABILITY = ReadUserData \
                        WriteUserData \
                        UserEnvironment \
                        LocalServices

    TARGET.EPOCHEAPSIZE = 0x20000 0x2000000
    TARGET.EPOCSTACKSIZE = 0x14000

    ICON = Crescendo.svg
    MMP_RULES += ALWAYS_BUILD_AS_ARM
    MMP_RULES += "OPTION GCCE -O3 -mcpu=arm1136j-s -fno-math-errno"
    MMP_RULES -= BYTEPAIRCOMPRESSTARGET
    MMP_RULES += NOCOMPRESSTARGET

    my_vendor = "; Vendor" \
        "%{\"Crescendo\"}" \
        ":\"Crescendo\""
    pkg_prerules = "; Crescendo v2.1 for Nokia 5800 XM"

    LIBS += -lmediaclientaudiostream \
            -lmediaclientaudio \
            -lhwrmvibraclient \
            -lremconcoreapi \
            -lremconinterfacebase \
            -letel3rdparty
}

!symbian {
    DEFINES += FPM_64BIT QT_EDITION=QT_EDITION_OPENSOURCE
    QMAKE_CXXFLAGS += -std=gnu++98 -Wall -Wextra -Wno-long-long
    LIBS += -lwinmm
    CONFIG += console
}
