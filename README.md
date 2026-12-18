<div align="center">

<img src="crescendo/Crescendo.svg" width="96" alt="Crescendo">

# Crescendo

**面向 Nokia 5800 XpressMusic 的原生触屏音乐播放器**

Symbian^1 · Qt 4.7.3 · 434 MHz ARM11 · 全定点 DSP

[![最新版本](https://img.shields.io/github/v/release/Rain5170/crescendo?style=flat-square&color=2ea44f)](../../releases)
[![许可证](https://img.shields.io/badge/License-GPL--2.0-blue?style=flat-square)](LICENSE)
[![平台](https://img.shields.io/badge/Platform-Symbian%5E1-0e7c7b?style=flat-square)](docs/BUILD.md)
[![Qt](https://img.shields.io/badge/Qt-4.7.3-41cd52?style=flat-square)](docs/BUILD.md)
[![贡献](https://img.shields.io/badge/PRs-Welcome-brightgreen?style=flat-square)](CONTRIBUTING.md)
[![贡献者](https://img.shields.io/badge/contributors-2-6f42c1?style=flat-square)](../../graphs/contributors)
[![Vibe Coding](https://img.shields.io/badge/Vibe%20Coding-8A2BE2?style=flat-square)](https://github.com/topics/vibe-coding)

</div>

---

## 这是什么

Crescendo 是给 2008 年的 Nokia 5800 XpressMusic 写的音乐播放器。那台机器只有 434 MHz 单核、128 MB 内存，没有 GPU，也没有浮点单元，市面上的播放器在它上面滑动会卡，后台播放耗电快。

这个项目换了一条路：音频引擎和全部音效以 24 位定点整数运算，界面逐像素自绘，解码与渲染共用一个事件循环按时间片调度。在低主频下界面保持流畅，后台播放时处理器占用降到最低。

| | |
| --- | --- |
| **解码** | WAV · FLAC · MP3（软件定点）；AAC / M4A / WMA / AMR（系统硬解） |
| **音效** | 7 段图示 EQ · 10 段参数 EQ · 耳机校准曲线 · DRE 谐波修复 · HRTF 空间音频 · 软限幅 |
| **智能 EQ** | 离线分析曲库的情绪特征，切歌时自动切换均衡曲线 |
| **曲库** | ID3 / APEv2 / Vorbis 标签 · GBK/UTF-16 编码 · CUE 分轨 · LRC 歌词 · M3U 歌单 |
| **界面** | Metro / Walkman 双主题 · 横竖屏 · Cover Flow · 口袋锁 · 侧键全程可调音量 |

## 界面

**Cover Flow · 横屏**

<img src="docs/evidence/shots_m4/640x360_metro_dark_coverflow.png" alt="Cover Flow 横屏" width="720">

**情绪地图 · 横屏**

<img src="docs/evidence/shots_m4/640x360_walkman_light_moodmap.png" alt="情绪地图横屏" width="720">

**竖屏 · Metro 深色**

| 正在播放 | 智能 EQ | 曲库 | 口袋锁 |
| --- | --- | --- | --- |
| <img src="docs/evidence/shots_m4/360x640_metro_dark_nowplaying.png" alt="正在播放" width="180"> | <img src="docs/evidence/shots_m4/360x640_metro_dark_effects_smart.png" alt="智能 EQ" width="180"> | <img src="docs/evidence/shots_m4/360x640_metro_dark_library_albums.png" alt="曲库" width="180"> | <img src="docs/evidence/shots_m4/360x640_metro_dark_pocket_lock_vol.png" alt="口袋锁" width="180"> |

<details>
<summary><b>更多截图</b>（Metro 深色 / Walkman 浅色，320×240 至 640×480）</summary>

**竖屏 · Metro 深色**

| 首页 | 音效抽屉 | 设置 | 队列 |
| --- | --- | --- | --- |
| ![](docs/evidence/shots_m4/360x640_metro_dark_home.png) | ![](docs/evidence/shots_m4/360x640_metro_dark_effects.png) | ![](docs/evidence/shots_m4/360x640_metro_dark_settings.png) | ![](docs/evidence/shots_m4/360x640_metro_dark_queue.png) |

**横屏 · Walkman 浅色**

| 正在播放 | 音效抽屉 | 曲库 | 外观设置 |
| --- | --- | --- | --- |
| ![](docs/evidence/shots_m4/640x360_walkman_light_nowplaying.png) | ![](docs/evidence/shots_m4/640x360_walkman_light_effects.png) | ![](docs/evidence/shots_m4/640x360_walkman_light_library_albums.png) | ![](docs/evidence/shots_m4/640x360_walkman_light_settings_appearance.png) |

</details>

## 下载与安装

安装包在 [Releases](../../releases) 页面。发布资源使用英文文件名（GitHub 会把资源名中的中文替换成点号）；下载后复制到手机存储卡（`E:\`），用文件管理按顺序安装：

| 顺序 | 文件 | 说明 |
| --- | --- | --- |
| 1 | `01_qt_runtime.sis` | Qt 4.7.3 运行库，约 12.5 MB，已装可跳过 |
| 2 | `02_crescendo_v2.1_selfsigned.sis` | 自签名版，未破解的原版机 |
| 2′ | `02_crescendo_v2.1_unsigned.sis` | 未签名版，已装 InstallServer 补丁的机器 |

两个主程序包版本一致（2.1.0，UID `0xE000A7B1`），功能相同，只差签名方式。自签名包在部分固件上会报"证书错误"，此时需用塞班签名工具重签，或改用未签名版。

音乐放在 `E:\Music\` 或 `E:\Sounds\`，默认只扫这两个目录，设置里可开全卡扫描。详细操作见[用户手册](docs/USER_MANUAL.md)。

## 为什么是定点

5800 XM 的 ARM11 没有浮点单元，浮点运算靠软件模拟，每次乘法要几十个周期。这个项目的音频路径上没有一个浮点数：

- 双二阶滤波器以 Q27 定点实现，系数预先取反以适配 ARM 的 `SMLAL` 乘累加指令
- libmad 以 `FPM_ARM` 模式编译，MP3 解码核心全部走 `smull`/`smlal`
- 重采样、HRTF、限幅器、FFT 全部定点，三角函数查表
- DSP 基准：GEQ 7 段 + DRE 2 档 + HRTF + 限幅处理 441,000 帧约 28 ms

曲库索引是自研的二进制格式，不用 SQLite，因为 SDK 里没有；界面以 QWidget 自绘而不用 QML，因为没有 Qt Quick 运行库。设计取舍的完整说明见 [docs/TRADEOFFS.md](docs/TRADEOFFS.md)。

## 从源码构建

### 目录结构

```
crescendo/          qmake 工程、全部源码、Symbian 资源
  crescendo.pro
  src/
    analysis/       情绪分析
    audio/          解码器、重采样、Symbian 音频输出、AudioEngine
    core/           设置、会话、日志、路径
    dsp/            定点 EQ / DRE / HRTF / 限幅 / FFT
    library/        标签解析、曲库索引、扫描、封面缓存
    platform/       音量键、震动、方向、来电监听
    ui/             页面、控件、主题、图标
third_party/        libmad、speexdsp、dr_flac、RemCon 导入库
tests/unit/         QtTest 单元测试（6 套）
tools/              导入表检查、测试媒体生成、校准转换、DSP 自测
docs/               构建指南、用户手册、设计说明、测试证据
```

### 桌面构建（Qt 4.8.7 + MinGW）

```bat
build_desktop.bat
```

产物为 `crescendo/release/Crescendo.exe`，用于运行单元测试、界面巡检与 DSP 基准。

### Symbian^1 交叉编译（Qt SDK 1.1.4，GCCE 4）

```bat
build_symbian.bat qmake
build_symbian.bat build
package_symbian.bat
repack_unsigned.bat
```

源码路径须为纯 ASCII，含中文字符会导致 Symbian Perl 工具链失败。`make sis` 会删除未签名包，两个打包脚本须按上述顺序运行。详细环境配置见 [docs/BUILD.md](docs/BUILD.md)。

## 测试

桌面构建下 6 套 QtTest 单元测试共 34 项，覆盖音量键、三种解码器、音频引擎、标签解析、千首曲库扫描、DSP 与智能 EQ 同步。完整结果见 [docs/TEST_REPORT.md](docs/TEST_REPORT.md) 与 `docs/evidence/`。

Symbian 产物通过 GCCE 编译审计（无 Thumb-1 回退）、E32 映像头检查、DLL 导入白名单与 dumpsis 验包。

> 以上验证均基于桌面 Qt 4.8 构建与 Symbian 静态校验，尚未在真机上完整实测。真机核对项见 [docs/DEVICE_CHECKLIST.md](docs/DEVICE_CHECKLIST.md)。

## 作者

| 维护者 | 分工 |
| --- | --- |
| <img src="https://avatars.githubusercontent.com/u/369352512?s=64&v=4" width="48"><br>[@Rain5170](https://github.com/Rain5170) | 模块编写 · 功能实现 · 测试 |
| <img src="https://avatars.githubusercontent.com/u/369925825?s=64&v=4" width="48"><br>[@badgateway-ymck](https://github.com/badgateway-ymck) | 代码提交 · 性能优化 · UI 设计 · Debug |

## 参与共建

无论是否写过代码，都可以参与：

- **真机测试**：手边有 5800 XM 的，按 [DEVICE_CHECKLIST.md](docs/DEVICE_CHECKLIST.md) 跑一遍，把结果以 Issue 形式反馈
- **反馈问题**：安装失败、播放卡顿、界面显示异常，附上机型、固件版本和日志
- **改进代码**：修 Bug、补功能、翻译界面文案，Fork 后提交 Pull Request
- **贡献素材**：主题配色、图标、耳机校准曲线

具体流程见 [CONTRIBUTING.md](CONTRIBUTING.md)。

## 许可

本项目以 [GPL-2.0](LICENSE) 发布。第三方组件（libmad GPL-2.0、speexdsp BSD-3、dr_flac MIT-0、Qt LGPL-2.1）的版权声明见 [docs/LICENSES.md](docs/LICENSES.md)。

Nokia 与 Symbian 为 Nokia Corporation 的商标，本项目与 Nokia 无关联。
