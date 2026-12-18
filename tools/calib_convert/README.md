# calib_convert —— 耳机校准曲线转换工具

把成熟软件的 EQ 导出物转换成 **Crescendo 音乐播放器（Nokia 5800 XM / Symbian）** 可导入的原生校准文件 `.ceq`。

`.ceq` 的精确语法与容错规范以 `docs/CALIBRATION_FORMAT.md` 为唯一权威标准，本工具严格按该文档生成 `.ceq`。

> 依赖：**仅使用 Python 3 标准库**（无需 numpy / pandas），因此既能在无第三方库的环境直接运行，也能打包成体积很小的单文件 exe。
>
> **本目录已附带预构建的 `convert_calibration.exe`**（PyInstaller 单文件，约 7.1 MB）：Windows 上无需安装 Python，直接双击、拖放文件或在命令行运行即可；已启用 UTF-8 控制台编码以正确显示中文。

---

## 目录结构

```text
tools/calib_convert/
├── convert_calibration.py   # 主转换程序（纯标准库，含 PEQ 拟合器）
├── convert_calibration.exe  # 预构建的 Windows 单文件可执行程序（无需 Python）
├── selftest.py              # 综合自检脚本（往返/拟合误差/非法/边界/超10段/CLI）
├── build_exe.bat            # PyInstaller 一键打包脚本
├── README.md                # 本文件
├── demo.ceq                 # 由 --demo 生成的演示输出
└── samples/
    ├── autoeq_ParametricEQ.txt            # 示例输入：AutoEq 参数型
    ├── autoeq_ParametricEQ.ceq            # 对应输出
    ├── Sennheiser_HD_600_ParametricEQ.txt # 真实 AutoEq 数据（MIT License）
    ├── Sennheiser_HD_600_ParametricEQ.ceq # 对应输出（10 段 PEQ）
    ├── Sony_WH-1000XM4_ParametricEQ.txt   # 真实 AutoEq 数据（MIT License）
    ├── Sony_WH-1000XM4_ParametricEQ.ceq   # 对应输出（10 段 PEQ）
    ├── Sennheiser_HD_600_GraphicEQ.txt    # 真实 AutoEq 127 点 GraphicEQ（MIT License）
    ├── Sennheiser_HD_600_GraphicEQ.ceq    # 对应输出（拟合 10 段 PEQ，max 0.46 / RMS 0.13 dB）
    ├── equalizerapo_GraphicEQ.txt         # 示例输入：Equalizer APO 图示型 + Preamp
    ├── equalizerapo_GraphicEQ.ceq         # 对应输出（拟合 4 段 PEQ）
    ├── generic_freq_gain.csv              # 示例输入：通用 freq,gain CSV
    └── generic_freq_gain.ceq              # 对应输出（拟合 6 段 PEQ）
```

---

## 支持的输入格式

| 格式 | 说明 | 示例 |
|---|---|---|
| **AutoEq ParametricEQ.txt** | `Preamp:` + `Filter N: ON <TYPE> Fc <Hz> Gain <dB> Q <Q>` | `Filter 1: ON PK Fc 100 Hz Gain 2.0 dB Q 1.0` |
| **AutoEq / Equalizer APO GraphicEQ** | `Preamp:` + `GraphicEQ: f1 g1; f2 g2; ...`（默认拟合为 ≤ 10 段 PEQ） | `GraphicEQ: 20 -0.2; 21 -0.2; ...` |
| **Peace（文本 / JSON `.peace`）** | Equalizer APO 语法或 JSON 增益数组 | `{"preamp": -2.5, "frequencies": [...], "gains": [...]}` |
| **CSV** | 两列 `freq, gain`，可带表头，逗号/分号/制表符分隔 | `100,-4.0` |
| **原生 `.ceq`** | 已是 `.ceq` 的文件（`filter:` / `graphic:`），规范化后重写 | `filter: PK 105 2.5 1.0` |

滤波器类型映射（含常见别名，大小写不敏感）：

```text
PK/PEAKING/PEQ → PK        LSC/LS/LOWSHELF → LSC     HSC/HS/HIGHSHELF → HSC
LP/LOWPASS → LP            HP/HIGHPASS → HP          NO/NOTCH → NO
BP/BANDPASS → BP           AP/ALLPASS → AP
```

> `LP/HP/NO/BP/AP` 的增益字段仅作占位，输出恒为 `0.0`。

---

## Windows 双击与拖放用法（无需命令行）

1. **直接双击 `convert_calibration.exe`**：
   自动进入 UTF-8 中文交互界面，提示输入或拖入待转换文件路径（也可输入 `demo` 生成 `demo.ceq`），输出同名 `.ceq` 到原文件同目录。
2. **文件拖放**：
   在 Windows 资源管理器中将单个或多个 `.txt` / `.csv` / `.peace` 文件直接拖到 `convert_calibration.exe` 图标上，转换完成后窗口会暂停显示结果（含 PEQ 拟合误差或警告）并等待按回车退出。
3. **拷贝到设备**：
   将生成的 `.ceq`（或原生支持的 AutoEq `ParametricEQ.txt`）放入手机存储卡目录 **`E:\Crescendo\Calibration\`**，在 Crescendo 中通过「设置 → 耳机校准 → 导入校准文件」加载。

---

## 命令行用法

```text
convert_calibration.exe INPUT [INPUT ...] [--output OUT] [--name NAME]
    [--format FORMAT] [--mode {peq,graphic}] [--overflow {top,truncate,refit,error}] [--demo] [--interactive]
```

| 参数 | 说明 |
|---|---|
| `INPUT` | 一个或多个输入文件路径（使用 `--demo` 或 `--interactive` 时省略） |
| `--output, -o OUT` | 输出 `.ceq` 路径。默认：与输入同目录、同主文件名、扩展名改为 `.ceq` |
| `--name, -n NAME` | 覆盖输出文件中的 `name:` 字段 |
| `--format, -f FORMAT` | `auto`（默认，自动探测）/ `autoeq` / `equalizerapo` / `csv` / `peace` / `ceq` |
| `--mode, -m MODE` | GraphicEQ / CSV 输出模式：`peq` 拟合为 ≤ 10 段 PEQ（默认）；`graphic` 输出 31 段图示点 |
| `--overflow POLICY` | 滤波器超 10 段策略：`top` 按 `|gain|` 保留前 10 段（默认）/ `truncate` 顺序截断 / `refit` 拟合合并 / `error` 报错 |
| `--demo` | 不读取输入，直接在当前目录生成演示 `demo.ceq` |
| `--interactive, -i` | 强制进入交互模式 |

退出码：`0` 成功；`1` 转换/解析失败（stderr 输出中文错误）；`2` 命令行参数错误。

---

## GraphicEQ / CSV 拟合为 ≤ 10 段 PEQ 与误差报告

对于 `GraphicEQ` 与 `CSV` 曲线，工具默认使用**贪心峰值拾取（按半高带宽估算初始 Q）+ Levenberg-Marquardt 非线性最小二乘精调**将其拟合为 **≤ 10 段 PEQ**（`PK`/`LSC`/`HSC` + `preamp` 偏置），并在标准输出 stdout 与 `.ceq` 注释行同时报告按输出精度量化后的**最大误差（Max Error）**与**均方根误差（RMS Error，单位 dB）**：

```text
转换完成: 由 127 个输入点拟合为 10 段 PEQ -> samples\Sennheiser_HD_600_GraphicEQ.ceq (最大误差: 0.46 dB, RMS 误差: 0.13 dB)
```

---

## 容错与边界处理

- **缺失字段/非法输入拒绝**：缺少 `Fc`、`PK/LSC/HSC` 缺少 `Gain` 或 `Q`、原生 `filter:` 字段数不为 4、未知滤波器类型、`Preamp:`/`sample_rate:` 缺值、奇数个 GraphicEQ 数值或无法识别的文件，均输出明确中文错误并以退出码 `1` 拒绝。
- **超范围钳制并警告**：频率钳制到 `[20, 20000]` Hz；增益/`preamp` 钳制到 `[-20.0, +12.0]` dB（拟合生成的 PEQ 段限制在 `[-12.0, +12.0]` dB、Q `[0.1, 10.0]`）；参数型 Q 钳制到 `[0.1, 30.0]`。每次钳制向 stderr 输出警告。
- **超过 10 段滤波器**：默认 `top` 策略按 `|gain|` 保留最重要的前 10 段（`LP/HP/NO/BP/AP` 优先保留，按原顺序输出）并向 stderr 与 `.ceq` 注释输出提示。
- **禁用滤波器**：`Filter N: OFF ...` 跳过并输出警告。

---

## 真实 AutoEq 示例数据来源与许可

以下真实样本来自 **AutoEq**（`https://github.com/jaakkopasanen/AutoEq`），采用 **MIT License**（Copyright (c) 2018-2022 Jaakko Pasanen）：

- `samples/Sennheiser_HD_600_ParametricEQ.txt` → `samples/Sennheiser_HD_600_ParametricEQ.ceq`
  `https://github.com/jaakkopasanen/AutoEq/blob/master/results/Rtings/Bruel%20%26%20Kjaer%205128%20over-ear/Sennheiser%20HD%20600/Sennheiser%20HD%20600%20ParametricEQ.txt`
- `samples/Sony_WH-1000XM4_ParametricEQ.txt` → `samples/Sony_WH-1000XM4_ParametricEQ.ceq`
  `https://github.com/jaakkopasanen/AutoEq/blob/master/results/Rtings/Bruel%20%26%20Kjaer%205128%20over-ear/Sony%20WH-1000XM4/Sony%20WH-1000XM4%20ParametricEQ.txt`
- `samples/Sennheiser_HD_600_GraphicEQ.txt` → `samples/Sennheiser_HD_600_GraphicEQ.ceq`
  `https://github.com/jaakkopasanen/AutoEq/blob/master/results/Rtings/Bruel%20%26%20Kjaer%205128%20over-ear/Sennheiser%20HD%20600/Sennheiser%20HD%20600%20GraphicEQ.txt`

---

## 验证与打包

### 运行自检

```text
python selftest.py
```

覆盖 7 个样本文件往返一致性、GraphicEQ/CSV 拟合误差阈值、31 段图示模式与 Peace JSON、10 种缺失/非法输入拒绝、超范围钳制与 `OFF` 跳过、4 种超 10 段滤波器策略以及端到端 CLI 调用（包括交互模式），应输出 `总计: 13 通过 / 0 失败`。

### 重新打包单文件 exe

```text
pyinstaller --onefile --name convert_calibration --console --clean --distpath . convert_calibration.py
```

或运行 `build_exe.bat`。
