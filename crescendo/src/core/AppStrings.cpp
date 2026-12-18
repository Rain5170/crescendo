#include "core/AppStrings.h"
#include "core/Settings.h"

namespace cr {

static const char *const kZh[Strings::Count] = {
    "Crescendo",            // AppName
    "首页",                 // NavHome
    "音乐库",               // NavLibrary
    "播放中",               // NavNowPlaying
    "搜索",                 // NavSearch
    "设置",                 // NavSettings
    "Cover Flow",           // NavCoverFlow
    "返回",                 // Back
    "更多",                 // More

    "歌曲",                 // TabSongs
    "专辑",                 // TabAlbums
    "艺术家",               // TabArtists
    "文件夹",               // TabFolders
    "播放列表",             // TabPlaylists
    "更多分类",             // MoreCategories
    "流派",                 // Genres
    "年代",                 // Years
    "我喜欢的",             // Favorites
    "最近播放",             // RecentPlayed
    "最常播放",             // MostPlayed
    "自建歌单",             // CustomPlaylists
    "播放全部",             // PlayAll
    "整专播放",             // PlayAlbum
    "播放此文件夹",         // PlayFolder
    "新建歌单",             // NewPlaylist
    "导入 M3U",             // ImportM3u
    "导出 M3U",             // ExportM3u
    "扫描音乐库",           // ScanLibrary
    "正在扫描...",          // Scanning
    "取消",                 // Cancel
    "暂无曲目，请扫描音乐库", // EmptyLibrary
    "排序",                 // SortBy
    "按标题",               // SortTitle
    "按艺术家",             // SortArtist
    "按专辑",               // SortAlbum
    "按时长",               // SortDuration
    "按添加时间",           // SortAdded

    "下一首播放",           // CtxPlayNext
    "加入队列",             // CtxAddQueue
    "加入歌单",             // CtxAddPlaylist
    "收藏",                 // CtxFavorite
    "取消收藏",             // CtxUnfavorite
    "查看专辑",             // CtxViewAlbum
    "文件信息",             // CtxFileInfo
    "删除文件",             // CtxDeleteFile

    "未在播放",             // NotPlaying
    "播放队列",             // QueueTitle
    "音效抽屉",             // EffectsTitle
    "音效总开关",           // DspMaster
    "播放模式",             // PlaybackMode
    "顺序播放",             // ModeSeq
    "列表循环",             // ModeListLoop
    "单曲循环",             // ModeSingleLoop
    "随机播放",             // ModeShuffle
    "DRE 音质修复",         // DreLabel
    "空间音频",             // SpatialLabel
    "关闭",                 // SpatialOff
    "近场",                 // SpatialNear
    "房间",                 // SpatialRoom
    "音乐厅",               // SpatialHall
    "自定义",               // SpatialCustom
    "A/B 对比",             // SpatialAb
    "图示 7 段",            // EqGeq7
    "参数 10 段",           // EqPeq10
    "智能",                 // EqSmart
    "预设",                 // Presets
    "应用并返回",           // SavePreset
    "耳机校准",             // CalibrationLabel
    "导入校准文件",         // CalibrationImport
    "关闭校准",             // CalibrationOff
    "系统解码·音效不可用",  // HwDecodeBadge
    "低码率音源，建议开启 DRE", // DreSuggest
    "睡眠定时",             // SleepTimer
    "关闭",                 // SleepOff
    "播完当前",             // SleepAfterTrack
    "口袋锁",               // PocketLock
    "点击下方大按钮解锁（音量键仍可用）", // PocketUnlockHint
    "歌词",                 // LyricsLabel
    "暂无歌词",             // NoLyrics

    "音量",                 // VolumeTitle
    "已静音",               // Muted
    "静音",                 // MuteBtn

    "外观",                 // SetAppearance
    "播放",                 // SetPlayback
    "声音与交互",           // SetSound
    "音乐库",               // SetLibrary
    "屏幕",                 // SetScreen
    "关于与诊断",           // SetAbout

    "主题风格",             // SetTheme
    "Metro 磁贴",           // ThemeMetro
    "Walkman 质感",         // ThemeWalkman
    "深浅模式",             // SetColorScheme
    "深色优先",             // DarkScheme
    "浅色模式",             // LightScheme
    "字体大小",             // SetFontSize
    "标准",                 // FontStandard
    "大号 (×1.15)",         // FontLarge
    "空闲氛围动画",         // SetIdleAnim
    "性能模式（低动画）",   // SetPerfMode
    "显示帧率",             // SetShowFps
    "界面语言",             // SetLanguage

    "无缝播放",             // SetGapless
    "ReplayGain 增益",      // SetReplayGain
    "关闭",                 // RgOff
    "曲目增益",             // RgTrack
    "专辑增益",             // RgAlbum
    "交叉淡入淡出",         // SetCrossfade
    "断点续播",             // SetResume
    "MP3 走系统硬件解码",   // SetHwMp3

    "振动反馈",             // SetVibra
    "关闭",                 // VibraOff
    "弱",                   // VibraLow
    "中",                   // VibraMid
    "强",                   // VibraHigh
    "音量步进",             // SetVolStep
    "线控双击下一曲",       // SetHeadsetMap

    "扫描目录管理",         // SetScanDirs
    "扫描整张存储卡",       // SetScanWholeCard
    "标签编码",             // SetTagEncoding
    "立即重扫",             // SetRescanNow
    "清除封面缓存",         // SetClearCache

    "屏幕方向",             // SetOrientation
    "自动旋转",             // OrientAuto
    "锁定竖屏",             // OrientPortrait
    "锁定横屏",             // OrientLandscape

    "版本信息",             // SetVersion
    "开源许可",             // SetLicenses
    "导出运行日志",         // SetExportLogs
    "DSP 性能测试",         // SetPerfBench

    "退出 Crescendo",       // ConfirmExitTitle
    "彻底退出",             // ExitApp
    "后台播放",             // BackgroundPlay
    "确认删除该音频文件？", // ConfirmDelete
    "确定",                 // Ok
    "是",                   // Yes
    "否",                   // No
    "搜索歌曲 / 艺术家 / 专辑 / 文件名", // SearchPlaceholder
    "未找到匹配内容",       // NoResults
    "未知艺术家",           // UnknownArtist
    "未知专辑"              // UnknownAlbum
};

static const char *const kEn[Strings::Count] = {
    "Crescendo",
    "Home",
    "Library",
    "Now Playing",
    "Search",
    "Settings",
    "Cover Flow",
    "Back",
    "More",

    "Songs",
    "Albums",
    "Artists",
    "Folders",
    "Playlists",
    "More Categories",
    "Genres",
    "Years",
    "Favorites",
    "Recently Played",
    "Most Played",
    "My Playlists",
    "Play All",
    "Play Album",
    "Play Folder",
    "New Playlist",
    "Import M3U",
    "Export M3U",
    "Scan Library",
    "Scanning...",
    "Cancel",
    "No tracks yet. Scan library to begin.",
    "Sort",
    "Title",
    "Artist",
    "Album",
    "Duration",
    "Added",

    "Play Next",
    "Add to Queue",
    "Add to Playlist",
    "Favorite",
    "Unfavorite",
    "View Album",
    "File Info",
    "Delete File",

    "Not Playing",
    "Play Queue",
    "Audio Effects",
    "Master Effects",
    "Play Mode",
    "Sequential",
    "Loop All",
    "Repeat One",
    "Shuffle",
    "DRE Enhance",
    "Spatial Audio",
    "Off",
    "Near Field",
    "Room",
    "Concert Hall",
    "Custom",
    "A/B Bypass",
    "Graphic 7-Band",
    "Parametric 10-Band",
    "Smart",
    "Presets",
    "Apply & Back",
    "Calibration",
    "Import Curve",
    "Disable Calibration",
    "System Codec (No DSP)",
    "Low bitrate track: DRE suggested",
    "Sleep Timer",
    "Off",
    "End of Track",
    "Pocket Lock",
    "Tap button below to unlock (Volume keys work)",
    "Lyrics",
    "No lyrics available",

    "Volume",
    "Muted",
    "Mute",

    "Appearance",
    "Playback",
    "Sound & Input",
    "Music Library",
    "Display",
    "About",

    "Theme",
    "Metro",
    "Walkman",
    "Color Scheme",
    "Dark",
    "Light",
    "Font Size",
    "Standard",
    "Large (x1.15)",
    "Idle Animation",
    "Performance Mode",
    "Show FPS",
    "Language",

    "Gapless Playback",
    "ReplayGain",
    "Off",
    "Track",
    "Album",
    "Crossfade",
    "Resume Playback",
    "HW MP3 Decode",

    "Haptics",
    "Off",
    "Low",
    "Medium",
    "High",
    "Volume Step",
    "Headset 2x Next",

    "Scan Folders",
    "Scan Entire Card",
    "Tag Encoding",
    "Rescan Now",
    "Clear Cover Cache",

    "Orientation",
    "Auto",
    "Portrait",
    "Landscape",

    "Version",
    "Open Source Licenses",
    "Export Logs",
    "DSP Benchmark",

    "Exit Crescendo",
    "Quit App",
    "Keep in Background",
    "Delete this audio file permanently?",
    "OK",
    "Yes",
    "No",
    "Search title / artist / album / filename",
    "No matching results",
    "Unknown Artist",
    "Unknown Album"
};

QString Strings::get(Id id) {
    int idx = (int)id;
    if (idx < 0 || idx >= Count) return QString();
    if (Settings::instance().language == Settings::LangEn) {
        return QString::fromUtf8(kEn[idx]);
    }
    return QString::fromUtf8(kZh[idx]);
}

} // namespace cr
