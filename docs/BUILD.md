# Crescendo v2 构建指南 (BUILD.md)

## 1. 工具链与环境

- **桌面端构建环境**：
  - Qt `4.8.7` Opensource（MinGW 版，`qmake` 须在 PATH 中）
    - Python `3.12.8`（运行 `tools/` 下的校验脚本）
- **Symbian^1 交叉编译环境**：
  - Symbian^1 Qt `4.7.3` SDK（Qt SDK 1.1.4，默认装在 `D:\QtSDK` 或 `C:\QtSDK`）
  - GCCE `4.x` + `abld` + `makesis` / `signsis`，随 Qt SDK 一并安装
  - RemCon 导入库补全脚本：`tools/setup_sdk_extras.bat`（已提取 `remconcoreapi{000a0000}.dso` 与 `remconinterfacebase{000a0000}.dso` 至 `third_party/symbian_import_libs/` 与 SDK `epoc32\release\armv5\lib\`）。

## 2. 桌面构建与测试（Qt 4.8）

1. 编译桌面主程序 `crescendo/release/Crescendo.exe`：
   ```bat
   build_desktop.bat
   ```
2. 运行单元测试（依次单独 `qmake` + `mingw32-make release`）：
   - `tests/unit/unit.pro` -> `tst_volume.exe`
   - `tests/unit/tst_decoders.pro` -> `tst_decoders.exe`
   - `tests/unit/tst_engine.pro` -> `tst_engine.exe`
   - `tests/unit/tst_tags.pro` -> `tst_tags.exe`
   - `tests/unit/tst_library.pro` -> `tst_library.exe`
   - `tests/unit/tst_dsp.pro` -> `tst_dsp.exe`
3. 运行全界面布局巡检与 DSP 基准测试：
   ```bat
   Crescendo.exe --shot docs\evidence\shots_m4 --data %TEMP%\crescendo_tour
   Crescendo.exe --bench
   ```

## 3. Symbian^1 SIS 交叉编译与校验

1. 若首次在新机器部署 SDK，先同步 RemCon DSO：
   ```bat
   tools\setup_sdk_extras.bat
   ```
2. 清理并构建 `Crescendo.sis` 与 `Crescendo_unsigned.sis`：
   ```bat
   build_symbian.bat clean
   build_symbian.bat qmake
   build_symbian.bat build
   build_symbian.bat sis
   build_symbian.bat unsigned_sis
   ```
3. 执行导入表白名单、E32 映像头与 SIS 内容检查：
   ```bat
   python tools\check_imports.py <QTSDK>\Symbian\SDKs\Symbian1Qt473\epoc32\release\gcce\urel\Crescendo.exe
   elf2e32.exe --dump=h <同上路径>\Crescendo.exe
   mkdir %TEMP%\dumpsis_tmp && cd /d %TEMP%\dumpsis_tmp
   dumpsis -l <仓库目录>\crescendo\Crescendo_unsigned.sis
   ```

## 4. 校准转换工具与打包

```bat
cd /d tools\calib_convert
python selftest.py
pyinstaller --onefile --name convert_calibration --console --clean convert_calibration.py
```
