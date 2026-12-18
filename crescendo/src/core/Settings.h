#ifndef CRESCENDO_CORE_SETTINGS_H
#define CRESCENDO_CORE_SETTINGS_H

#include <QString>
#include <QStringList>

namespace cr {

class Settings {
public:
    enum ThemeStyle { Metro = 0, Walkman = 1 };
    enum OrientMode { OrientAuto = 0, OrientPortrait = 1, OrientLandscape = 2 };
    enum VibraLevel { VibraOff = 0, VibraLow = 1, VibraMid = 2, VibraHigh = 3 };
    enum FontScale  { FontStandard = 0, FontLarge = 1 };
    enum ReplayGainMode { RgOff = 0, RgTrack = 1, RgAlbum = 2 };
    enum TagEncoding { EncAuto = 0, EncGbk = 1, EncLatin1 = 2 };
    enum Language { LangZh = 0, LangEn = 1 };

    static Settings &instance();

    void resetDefaults();
    void load();
    void save();
    void saveSoon(int delayMs = 800);
    void flushPendingSave();
    void setAutoEqEnabled(bool on);

    // Appearance
    ThemeStyle theme;
    bool darkMode;
    FontScale fontScale;
    bool idleAnimation;
    bool performanceMode;
    bool showFps;

    // Playback
    bool gapless;
    ReplayGainMode replayGain;
    int crossfadeSec; // 0, 1, 3, 5
    bool resumeOnStart;
    bool hwMp3Decode;
    int playbackMode; // 0=Seq, 1=ListLoop, 2=SingleLoop, 3=Shuffle

    // Sound / Input
    int volume;
    int volumeStep; // 5 or 10
    bool muted;
    VibraLevel vibraLevel;
    bool headsetDoubleClickNext;
    int eqMode; // 0=GEQ7, 1=PEQ10, 2=Smart
    int prevManualEqMode; // 0=GEQ7, 1=PEQ10
    int smartEqChannel;   // -1=none, 0..5=channel
    bool dspMaster;
    int dreLevel; // 0..3
    int hrtfPreset; // 0=off, 1=near, 2=room, 3=hall, 4=custom
    int hrtfWidth;
    int hrtfAzimuth;
    int hrtfReverb;
    QString calibrationPath;
    bool calibrationEnabled;
    int geqBands[7];
    int peqFreq[10];
    int peqGain[10]; // dB * 10
    int peqQ[10];    // Q * 10

    // Library
    QStringList scanRoots;
    QStringList scanExcludeDirs; // absolute paths skipped while scanning
    bool scanWholeCard;
    TagEncoding tagEncoding;
    bool analysisAsk;      // ask before generating mood analysis data
    bool analysisAutoEq;   // apply the recommended EQ automatically

    // Screen & Locale
    OrientMode orientMode;
    Language language;

private:
    Settings();
    Settings(const Settings &);
    Settings &operator=(const Settings &);
};

} // namespace cr

#endif // CRESCENDO_CORE_SETTINGS_H
