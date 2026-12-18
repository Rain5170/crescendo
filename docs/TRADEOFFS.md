# 设计取舍与已知限制说明 (TRADEOFFS.md)

为了在 **Nokia 5800 XpressMusic（Symbian S60 第五版 / Symbian^1、434 MHz ARM11、128 MB RAM、无 GPU、Qt 4.7.3）** 上实现可靠编译与运行，并受限于当前 PC 开发环境条件，本项目做了如下明确、诚实的工程取舍：

1. **GUI 方案采用 Route B（Qt 4.7.3 Widgets 自绘）而非 QML / QtMobility**
   - SDK 内仅预置并可链接官方 `qt.sis` 4.7.3 Core/Gui；不包含 Qt Quick 1.1 运行库及 QtMobility（Sensors/MultimediaKit）。全自绘 QWidget 不仅内存占用可控，也无需额外打包高风险依赖。
2. **本地音乐库索引采用二进制 `library.idx` 替代 SQLite**
   - Symbian^1 Qt 4.7.3 SDK 缺少 `sqldb.dso` / `sqlite3.dso` 及 Qt SQL 驱动插件。自研版本化二进制索引（带魔数、校验与增量修改时间比对）冷扫与增量扫描更轻量且零外部库依赖。
3. **自动旋转采用窗口属性（`WA_AutoOrientation` 等）而非底层加速度计**
   - SDK 中不存在 `sensrvclient.dso` / `accmonitor.dso`。通过 Qt 窗口属性设置 `OrientAuto / OrientPortrait / OrientLandscape` 在真机上由系统窗口管理器控制方向切换；真机实测结果待验证。
4. **RemCon 导入库（`remconcoreapi` / `remconinterfacebase`）来自 Belle SDK 提取**
   - Symbian^1 Qt 4.7.3 SDK 默认未附带这两枚 `.dso`，但 Nokia 5800 XM ROM 固件内建对应 DLL (`[101f9067]`)。已提供可重复提取脚本 `tools/setup_sdk_extras.bat` 并将提取件随仓库保存。
5. **解码格式取舍（省去 OGG Vorbis Tremor 与 APE）**
   - 软解码严格覆盖并单测验证 **WAV（8/16/24/32 PCM + float）、FLAC（`dr_flac`）、MP3（`libmad` `FPM_64BIT` + LAME/Xing 无缝拼接）**；**AAC / M4A / WMA / AMR** 与可选 **MP3 硬件路径**走 Symbian `CMdaAudioPlayerUtility`。**OGG Vorbis (Tremor)**（P1 可选项）与 **APE** 本版本未集成，不提供伪装支持。
6. **测试环境边界（桌面 Qt 4.8 vs 真实 5800 XM / S60 模拟器）**
   - 本开发机未运行 S60 5th 模拟器，也无真机连接。所有可执行运行测试均为 **桌面 Qt 4.8.7 + MinGW 构建验证，非 S60 模拟器，待真机确认**；Symbian 产物通过 GCCE 4 编译、E32Header 校验、白名单 DLL 导入校验与 `dumpsis -l` 验证。
7. **2 小时超长烤机与真机硬件路径验证**
   - 物理耳机热插拔、真实 3G 通话中断、物理 RemCon 侧键重复率、434 MHz ARM11 上真实 10 秒 DSP CPU 占用比，以及超长时段 Symbian 内存驻留均记录在 `DEVICE_CHECKLIST.md` 供真机首测核对。
