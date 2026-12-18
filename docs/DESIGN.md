# Crescendo v2 架构与交互设计说明 (DESIGN.md)

## 1. 技术架构与总体目标

Crescendo v2 面向 **Nokia 5800 XpressMusic（Symbian S60 v5 / Symbian^1，360×640 电阻式单点触摸屏，ARM11 434 MHz，128 MB RAM，无 GPU）**，基于 **Qt 4.7.3 Widgets 自绘（Route B）** 与全链路 **24-bit 定点音频管线** 构建。

```
+-----------------------------------------------------------------------+
| UI Shell (AppShell)                                                   |
|  TopBar (返回/长按回首页 · 面包屑 · 时钟 · 搜索)                      |
|  NavStack (Home / Library / Collection / NowPlaying / Effects / ...)  |
|  MiniPlayer (封面 · 标题/艺人 · 播放/暂停)                            |
|  System Overlays (总是置顶: VolumeOverlay · Toast)                    |
|  Modal Overlays (PocketLock · IdleOverlay · ContextMenu · ModalDialog)|
+-----------------------------------------------------------------------+
          |                    |                      |
          v                    v                      v
+-------------------+  +---------------+  +-----------------------------+
| VolumeKeys (RemCon|  | LibraryIndex  |  | AudioEngine & DecodeWorker  |
| + qApp EventFilter|  | binary .idx   |  | SW: WAV/FLAC/MP3(libmad64)  |
| + CallMonitor     |  | Tag/CUE/LRC/  |  |     speexdsp -> DspChain    |
| + HWRMVibra       |  | M3U8/Cover    |  | HW: CMdaAudioPlayerUtility  |
+-------------------+  +---------------+  +-----------------------------+
```

## 2. 站点地图 (Sitemap)

```mermaid
flowchart TD
    Home["首页 (HomePage)"] --> Lib["音乐库 (LibraryPage)"]
    Home --> NP["正在播放 (NowPlayingPage)"]
    Home --> Search["全局搜索 (SearchPage)"]
    Home --> Settings["设置 (SettingsPage)"]
    Home --> CF["封面流 (CoverFlowPage 横屏)"]

    Lib --> TabSongs["歌曲 (支持排序/播放全部)"]
    Lib --> TabAlbums["专辑网格"]
    Lib --> TabArtists["艺术家"]
    Lib --> TabFolders["文件夹"]
    Lib --> TabPl["播放列表与更多分类"]

    TabAlbums --> ColAlbum["专辑详情"]
    TabAlbums --> CF
    TabArtists --> ColArtist["艺术家详情"]
    TabFolders --> ColFolder["文件夹详情"]
    TabPl --> SmartPl["喜欢 / 最近 / 最常"]
    TabPl --> CustomPl["自建歌单 (.m3u8)"]
    TabPl --> Genres["流派列表"]
    TabPl --> Years["年代列表"]

    NP --> Effects["音效抽屉 (单页滚动)"]
    NP --> Queue["播放队列 (拖拽重排)"]
    NP --> Lock["口袋锁 (单按钮解锁)"]

    Settings --> SetSub["6 组单级设置页 (外观/播放/声音/库/屏幕/关于与压测)"]
```

## 3. 从首页可达步数审计表

| 目标页面 / 核心功能 | 从首页出发操作路径 | 点击次数 | 说明 |
| :--- | :--- | :---: | :--- |
| 正在播放 | 点击首页“播放中”或底部 MiniPlayer | **1** | 直达全功能播放页 |
| 全局搜索 | 点击右上角放大镜或首页“搜索” | **1** | 即时聚焦并增量搜索 |
| Cover Flow 封面流 | 横屏首页“Cover Flow”磁贴 | **1** | 横屏专属入口；音乐库专辑页亦可达 |
| 音乐库（全部歌曲/播放全部） | 首页 → 音乐库 → 点曲目/播放全部 | **2** | 符合高频操作两步直达 |
| 播放队列 | 正在播放 → 队列按钮 | **2** | 支持上移/下移与移除 |
| 音效抽屉（GEQ/PEQ/DRE/HRTF/校准） | 正在播放 → 音效按钮 | **2** | 单页滚动，无嵌套弹窗 |
| 口袋锁 | 正在播放 → 锁定按钮 | **2** | 音量键在锁屏期间仍可调节 |
| 设置子组（含 DSP 压测/日志导出） | 首页 → 设置 → 对应分组 | **2** | 所有分组仅单级深度 |
| 专辑详情 / 艺术家 / 文件夹 | 首页 → 音乐库 → 对应标签 → 项 | **3** | 满足 `≤ 3` 步到达所有分类页 |
| 歌曲上下文菜单（7 项+更多） | 歌曲行右侧按钮或长按 600ms | **2–3** | 下一首/入队/歌单/收藏/查看专辑/信息/删除 |

## 4. 全场景实体音量键设计（零漏网优先级）

1. **Symbian RemCon 目标 (`CRemConInterfaceSelector` + `CRemConCoreApiTarget`)**：在事件到达 Qt 控件树之前由音频系统远程控制服务端直接送达（`ERemConCoreApiVolumeUp / Down / Mute / PausePlayFunction ...`），并立即回送 `SendResponse(KErrNone)` 防止阻塞队列；长按启动 400ms→120ms 自动连发定时器。
2. **`qApp` 全局 `eventFilter`**：兜底拦截 `Qt::Key_VolumeUp / Key_VolumeDown / Key_VolumeMute`（包含焦点位于 `QLineEdit`、模态 `QDialog`、上下文菜单、口袋锁、空闲动画等全部状态），并在 150ms 窗口内与 RemCon 去重，避免单次按键双倍步进。
3. **始终置顶的音量浮层 (`VolumeOverlay`)**：每次 `VolumeController::volumeChanged` 触发 `AppShell::raiseSystemOverlays()`，强制将 `VolumeOverlay` 与 `Toast` 置于 `PocketLock`、`IdleOverlay`、`ContextMenu`、`ModalDialog` 之上；且在口袋锁状态下调节音量**绝不解除锁定**。
4. **软硬路径统一联动 (`computeSplitVolume`)**：0–100 总音量映射到设备硬件阶梯 `hwStep` 与 Q15 软件微调增益 `swQ15`；走 Symbian `CMdaAudioPlayerUtility` 硬解时同步映射到底层 `SetVolume()`。

## 5. 24-bit 定点 DSP 音频处理流水线

所有软解码样本统一转换为 44100 Hz 立体声（`speexdsp FIXED_POINT`, quality=4），进入 24-bit 定点中间态（`PCM24`, `[-2^23, +2^23)`，内部滤波累加器保留至 `±2^29` 即 `+36 dB` 余量）：

```
Decoder (PCM16/24/32/Float -> PCM24)
   │
   ├─[若主开关关闭 或 增益/EQ/校准/DRE/HRTF 全为中性]──> 位精确直通 clamp16(s >> 8)
   │
   ▼
ReplayGain (Q15) ─> GEQ 7段 / PEQ 10段 (Q27 DF1 Biquad) ─> 耳机校准 (最多10段 PEQ + Preamp)
   │
   ▼
DRE 修复 (3.6kHz HP -> Q23 软饱和谐波混合 + 7.5kHz Shelf) ─> HRTF 空间音频 (M/S + ITD + 头影LP + 早反射)
   │
   ▼
软限幅 Limiter ─> 四舍五入并饱和转换 pcm24ToInt16 -> Out16 (PCMStream / WaveOut / NullSink)
```

## 6. 电阻屏与双主题布局红线（桌面 Qt 4.8 巡检截图样例）

- 所有可点击控件保证 `≥ 48 px` 触控热区、间距 `≥ 8 px`、边距 `≥ 8 px`、最小字号 `≥ 16 px`（大号字 `×1.15`，分辨率缩放按 `360×640` / `640×360` 基准等比缩放），无悬停态、无多指手势。
- 代表性页面截图（详见 `docs/evidence/shots_m4/` 共 52 张巡检截图）：
  - Metro 竖屏首页：`evidence/shots_m4/360x640_metro_dark_home.png`
  - Metro 专辑网格：`evidence/shots_m4/360x640_metro_dark_library_albums.png`
  - Metro 正在播放：`evidence/shots_m4/360x640_metro_dark_nowplaying.png`
  - Walkman 浅色横屏播放：`evidence/shots_m4/640x360_walkman_light_nowplaying.png`
  - 音效抽屉：`evidence/shots_m4/360x640_metro_dark_effects.png`
  - 横屏 Cover Flow：`evidence/shots_m4/640x360_metro_dark_coverflow.png`
  - 口袋锁 + 置顶音量浮层：`evidence/shots_m4/360x640_metro_dark_pocket_lock_vol.png`
  - 上下文 7 项菜单：`evidence/shots_m4/360x640_metro_dark_context_menu.png`
