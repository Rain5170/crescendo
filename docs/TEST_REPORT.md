# Crescendo v2 测试与验证报告 (TEST_REPORT.md)

> ⚠️ **严格环境标注**：本报告中的全部可执行单元测试、UI 巡检、基准跑分与烤机均在 **桌面 Qt 4.8 构建验证，非 S60 模拟器，待真机确认** 环境下实测完成；Symbian 端产物已完成 GCCE 4 交叉编译、E32 映像头验证、白名单导入表校验与 `dumpsis -l` 解包清单验证。所有未能在真实 Nokia 5800 XM 上运行的硬件测试均已如实列出于 `DEVICE_CHECKLIST.md`。

---

## 一、单元测试汇总（桌面 Qt 4.8.7 / MinGW 4.8.2，最终代码编辑后全量重跑）

> 环境：**桌面 Qt 4.8 构建验证，非 S60 模拟器，待真机确认**（证据：`evidence/unit_all_final.txt`）

| 测试套件 | 结果 | 关键实测指标 |
| :--- | :--- | :--- |
| `tst_volume` | **5 passed, 0 failed** | `stepUp/Down`、硬件/软件拆分缩放、`Mute`；`Home/Library/NowPlaying/Queue/Effects/Search(QLineEdit聚焦)/Settings/SettingsSub/CoverFlow` 及 `ContextMenu/ModalDialog/PocketLock/IdleOverlay` 停止与播音双状态下实体音量键全通过，且置顶不解锁口袋锁 |
| `tst_decoders` | **7 passed, 0 failed** | WAV 16/24-bit 位精确；FLAC 16/24-bit 位精确；MP3 CBR SNR `125.921 dB` (lag 0, 88200/88200)、VBR SNR `126.24 dB` (88200/88200)、Mono 22kHz SNR `122.082 dB` (44100/44100) LAME 无缝裁切完全精确；损坏文件安全返回报错不崩溃；Seek 与 `speexdsp` 定点重采样通过 |
| `tst_engine` | **4 passed, 0 failed** | 3 段无缝拼接 `gapless_01..03` 连播全程 **0 underrun**；随机洗牌袋不重复；损坏曲目自动跳过 + 会话位置持久化恢复通过 |
| `tst_tags` | **5 passed, 0 failed** | ID3v1/v2 (UTF-8 / UTF-16 / GBK)、大图 APIC 封面、FLAC Vorbis / MP4 / APE 标签、文件名回退；CUE 分轨、LRC 同步歌词、M3U/M3U8 解析通过 |
| `tst_library` | **3 passed, 0 failed** | 1000 首媒体库 + CUE（1003 条曲目）冷扫描耗时 **626 ms**（本机最终回归）；增量重扫耗时 **45 ms**；分类（专辑/艺术家/流派/年代/文件夹）、搜索、收藏/统计、歌单增删改与损坏 `library.idx` 恢复通过 |
| `tst_dsp` | **7 passed, 0 failed** | Q27 DF1 Biquad 30 点扫频（31.5 Hz..16 kHz）最大实测误差：**Peaking +6dB = `0.0895 dB`**、**Peaking -6dB = `0.0962 dB`**、**LowShelf +6dB = `0.0958 dB`**、**HighShelf -6dB = `0.0907 dB`**（均远低于 `0.5 dB` 阈值）；位精确直通 `0` 差；全 +12 dB + DRE 3 + HRTF Hall 满幅压力测试无溢出/回绕；HD 600 AutoEq `.txt`/`.ceq`、>10 段按 `|Gain|` 截断、超范围钳位及缺字段拒收全部通过；DRE 与 HRTF 交叉耳差/活跃度通过 |
| **合计** | **31 passed, 0 failed, 0 skipped** | — |

---

## 二、桌面 UI 布局红线巡检 (`ShotTour`)

> 环境：**桌面 Qt 4.8 构建验证，非 S60 模拟器，待真机确认**（证据：`evidence/layout_lint_m4.md` 与 `evidence/shots_m4/`）

- **扫描分辨率与主题**：`360×640`（Metro 深色 / Walkman 深色）、`640×360`（Metro 深色 / Walkman 浅色）、`640×480`、`320×240`。
- **覆盖页面与浮层**：首页、音乐库（歌曲/专辑网格）、专辑详情、正在播放（竖/横屏）、播放队列、音效抽屉、搜索页、设置与外观子页、`Cover Flow`、上下文 7 项菜单、口袋锁 + 置顶音量浮层、空闲氛围动画。
- **审计结果**：共审计 **52 张** 截图，**Status: PASS (0 violations)**（触控面积 `≥ 48 px` 等比缩放、最小字号、边距、间距零重叠，经人工逐张抽检修复动画过渡截屏、UTF-8 中点、Toast 截断与 Cover Flow 笔刷遮挡）。

---

## 三、定点 DSP 基准性能 (`--bench`)

> 环境：**桌面 Qt 4.8 构建验证，非 S60 模拟器，待真机确认**（证据：`evidence/bench_desktop.txt`）

- 管线：`GEQ7 + DRE2 + HRTF(Room) + Limiter`
- 负载：441,000 立体声帧（10.0 秒 @ 44100 Hz PCM24 → int16）
- 桌面端实测：`elapsed_ms=75`, `cpu_pct=0.75%`（434 MHz ARM11 真机表现待真机在“设置 → 关于与诊断 → DSP 性能测试”核实）。

---

## 四、空输出稳定性烤机 (`--soak 360 --null-audio`)

> 环境：**桌面 Qt 4.8 构建验证，非 S60 模拟器，待真机确认**（证据：`evidence/soak_memory.csv`）

- 启动命令：`Crescendo.exe --soak 360 --null-audio --music E:\crescendo_testdata\lib1000 --data E:\crescendo_dl\soak_data`（共运行 **360 秒**，每 20 秒采样一次进程 WorkingSet 与 Private Memory，共 19 个采样点）。
- 实测结果：
  - 进程正常退出，`ExitCode = 0`，日志零报错/警告。
  - 生成并持久化曲库索引 `library.idx`（475,577 B）、队列状态 `session.dat`（122,964 B）、播放统计 `stats.dat`（140,011 B）。
  - 内存轨迹：冷扫描峰值 `WorkingSet = 33,256 KB / Private = 29,116 KB`（第 60–80s）；扫描完成后回落并在后半程（200s–360s）稳定锁定在 **`WorkingSet = 26,464 KB / Private = 22,496 KB`**，后段完全持平（`0 KB` 爬升，无内存泄漏）。
  - *注：真实 2 小时物理硬件/MMF 烤机见 `DEVICE_CHECKLIST.md`。*

---

## 五、耳机校准转换工具测试 (`calib_convert`)

> 环境：Python `3.12.8` / PyInstaller 单文件 `convert_calibration.exe`（证据：`evidence/calib_selftest.txt`）

- `selftest.py`：**总计 13 通过 / 0 失败**。
- 实测样本：
  - `Sennheiser_HD_600_ParametricEQ.txt` → 10 段 PEQ（preamp `-6.1 dB`）
  - `Sony_WH-1000XM4_ParametricEQ.txt` → 10 段 PEQ（preamp `-6.6 dB`）
  - `Sennheiser_HD_600_GraphicEQ.txt`（127 点 GraphicEQ）→ Levenberg-Marquardt 拟合为 10 段 PEQ，量化后 **最大误差 `0.46 dB` / RMS 误差 `0.13 dB`**
  - 10 项缺字段/畸形输入全部拒收，边界钳位与 4 种超 10 段策略均通过。

---

## 六、Symbian^1 交叉编译与二进制静态验证

> 证据：`evidence/imports_final.txt`、`evidence/e32_final.txt`、`evidence/dumpsis_final.txt`

- **构建产物**：
  - `Crescendo.exe`（GCCE ARMv5 `urel`）：**741,324 bytes**（`NOCOMPRESSTARGET` 未压缩，Heap `128 KB .. 32 MB`，Stack `81,920 bytes`，UID3 `0xE000A7B1`）
  - `Crescendo_unsigned.sis`：**467,664 bytes**
  - `Crescendo.sis`（自签名）：**468,456 bytes**
- **E32Header 校验 (`verify_e32_eka2.py`)**：`[PASS] Valid Symbian OS v9.x (EKA2) E32ImageHeaderV executable.`，HeaderCRC `0xCEBCF5CD`。
- **DLL 导入白名单校验 (`check_imports.py`)**：共导入 14 个 DLL（`HWRMVibraClient`、`QtCore`、`QtGui`、`dfpaeabi`、`drtaeabi`、`etel3rdparty`、`euser`、`libc`、`libm`、`libstdcpp`、`mediaclientaudiostream`、`mediaclientaudio`、`remconcoreapi`、`remconinterfacebase`），`remconcoreapi import present: True`，`[PASS] All imports are in Nokia 5800 XM allowlist.`
- **SIS 解包清单校验 (`dumpsis -l`)**：完整包含 `!:\sys\bin\Crescendo.exe`（`LocalServices` / `ReadUserData` / `WriteUserData` / `UserEnvironment`）、`Crescendo.rsc`、`Crescendo.mif` 及 `Crescendo_reg.rsc`，4 项权限头匹配一致。
