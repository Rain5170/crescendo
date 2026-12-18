#ifndef CRESCENDO_CORE_STRINGS_H
#define CRESCENDO_CORE_STRINGS_H

#include <QString>

namespace cr {

class Strings {
public:
    enum Id {
        AppName = 0,
        NavHome,
        NavLibrary,
        NavNowPlaying,
        NavSearch,
        NavSettings,
        NavCoverFlow,
        Back,
        More,

        // Library tabs & subpages
        TabSongs,
        TabAlbums,
        TabArtists,
        TabFolders,
        TabPlaylists,
        MoreCategories,
        Genres,
        Years,
        Favorites,
        RecentPlayed,
        MostPlayed,
        CustomPlaylists,
        PlayAll,
        PlayAlbum,
        PlayFolder,
        NewPlaylist,
        ImportM3u,
        ExportM3u,
        ScanLibrary,
        Scanning,
        Cancel,
        EmptyLibrary,
        SortBy,
        SortTitle,
        SortArtist,
        SortAlbum,
        SortDuration,
        SortAdded,

        // Context menu
        CtxPlayNext,
        CtxAddQueue,
        CtxAddPlaylist,
        CtxFavorite,
        CtxUnfavorite,
        CtxViewAlbum,
        CtxFileInfo,
        CtxDeleteFile,

        // Now playing & effects
        NotPlaying,
        QueueTitle,
        EffectsTitle,
        DspMaster,
        PlaybackMode,
        ModeSeq,
        ModeListLoop,
        ModeSingleLoop,
        ModeShuffle,
        DreLabel,
        SpatialLabel,
        SpatialOff,
        SpatialNear,
        SpatialRoom,
        SpatialHall,
        SpatialCustom,
        SpatialAb,
        EqGeq7,
        EqPeq10,
        EqSmart,
        Presets,
        SavePreset,
        CalibrationLabel,
        CalibrationImport,
        CalibrationOff,
        HwDecodeBadge,
        DreSuggest,
        SleepTimer,
        SleepOff,
        SleepAfterTrack,
        PocketLock,
        PocketUnlockHint,
        LyricsLabel,
        NoLyrics,

        // Volume
        VolumeTitle,
        Muted,
        MuteBtn,

        // Settings groups
        SetAppearance,
        SetPlayback,
        SetSound,
        SetLibrary,
        SetScreen,
        SetAbout,

        SetTheme,
        ThemeMetro,
        ThemeWalkman,
        SetColorScheme,
        DarkScheme,
        LightScheme,
        SetFontSize,
        FontStandard,
        FontLarge,
        SetIdleAnim,
        SetPerfMode,
        SetShowFps,
        SetLanguage,

        SetGapless,
        SetReplayGain,
        RgOff,
        RgTrack,
        RgAlbum,
        SetCrossfade,
        SetResume,
        SetHwMp3,

        SetVibra,
        VibraOff,
        VibraLow,
        VibraMid,
        VibraHigh,
        SetVolStep,
        SetHeadsetMap,

        SetScanDirs,
        SetScanWholeCard,
        SetTagEncoding,
        SetRescanNow,
        SetClearCache,

        SetOrientation,
        OrientAuto,
        OrientPortrait,
        OrientLandscape,

        SetVersion,
        SetLicenses,
        SetExportLogs,
        SetPerfBench,

        // Dialogs & prompts
        ConfirmExitTitle,
        ExitApp,
        BackgroundPlay,
        ConfirmDelete,
        Ok,
        Yes,
        No,
        SearchPlaceholder,
        NoResults,
        UnknownArtist,
        UnknownAlbum,

        Count
    };

    static QString get(Id id);
};

inline QString trStr(Strings::Id id) { return Strings::get(id); }

} // namespace cr

#endif // CRESCENDO_CORE_STRINGS_H
