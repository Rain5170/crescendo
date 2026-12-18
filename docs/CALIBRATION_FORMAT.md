# 耳机校准文件格式说明（Crescendo CEQ v1）

本文档定义 Crescendo 播放器导入耳机校准曲线所使用的原生文件格式，以及程序如何识别、解析、容错并加载该文件；同时说明与 AutoEq / Equalizer APO / Peace 等成熟软件导出格式的兼容关系与转换工具行为。

> 单位与约定：频率一律为 **Hz**（有效范围 **20 Hz ~ 20000 Hz**）；增益一律为 **dB**；Q 值为无量纲品质因数；`;`、`,`、`:`、`=` 均可作为字段分隔符，解析器对其一视同仁。数值允许带 `Hz`、`dB`、`db` 等后缀，解析器会剥离。所有关键字**大小写不敏感**。

---

## 1. 原生格式：`.ceq` 文本文件

- 编码：UTF-8（ASCII 兼容；BOM 可选，会被忽略）。
- 换行：LF 或 CRLF 均可。
- 每行一条指令；以 `#` 开头的行视为注释，空行忽略。
- 文件扩展名：`.ceq`（大小写不敏感）。

### 1.1 文件头与全局设置（均可选）

| 字段 | 含义 | 单位/范围 | 默认值 |
|---|---|---|---|
| `# Crescendo CEQ v1` | 可选的文件标识，帮助程序识别 | — | — |
| `name: <名称>` | 显示名称（如耳机型号） | 字符串 | 文件名（不含扩展名） |
| `device: <名称>` | 目标耳机型号（备注） | 字符串 | 空 |
| `preamp: <dB>` | 全局前级增益（防止 EQ 削波） | dB，`-20.0 ~ +12.0` | `0.0` |
| `sample_rate: <Hz>` | 曲线设计所用的采样率 | Hz，正整数 | `44100` |

示例：

```text
# Crescendo CEQ v1
name:   Sony WH-1000XM4
device: Sony WH-1000XM4
preamp: -6.6
sample_rate: 44100
```

### 1.2 图示均衡点（Graphic EQ）

逐点给出「频率 → 增益」。点按出现的先后顺序排列，频率不必等间隔，程序会在 `20 Hz ~ 20000 Hz` 对数频率域内插值或拟合为 ≤ 10 段 PEQ：

```text
graphic: 20 -1.0
graphic: 25 -1.2
graphic: 31.5 -1.4
...
graphic: 20000 -0.5
```

也接受 Equalizer APO 风格的**紧凑写法**（一行多个点，用 `;` 分隔）：

```text
GraphicEQ: 20 -1.0; 25 -1.2; 31.5 -1.4; 40 -1.3; ...; 20000 -0.5
```

### 1.3 参数均衡滤波器（Parametric EQ）

每行一个双二阶（biquad）滤波器，最多 **10 段**，格式：

```text
filter: <类型> <频率Hz> <增益dB> <Q>
```

`<类型>`（大小写不敏感，兼容常见别名）：

| 类型 | 别名 | 增益含义 | 有效参数范围 |
|---|---|---|---|
| `PK` | `PEAKING`、`PEQ` | 峰值增益（dB） | 频率 `20~20000` Hz，增益 `-20.0~+12.0` dB，Q `0.1~30.0` |
| `LSC` | `LS`、`LOWSHELF` | 低频搁架增益（dB） | 同上 |
| `HSC` | `HS`、`HIGHSHELF` | 高频搁架增益（dB） | 同上 |
| `LP` | `LOWPASS` | 忽略（写 `0` 占位） | 频率 `20~20000` Hz，Q `0.1~30.0` |
| `HP` | `HIGHPASS` | 忽略（写 `0` 占位） | 同上 |
| `NO` | `NOTCH` | 忽略（写 `0` 占位） | 同上 |
| `BP` | `BANDPASS` | 忽略（写 `0` 占位） | 同上 |
| `AP` | `ALLPASS` | 忽略（写 `0` 占位，用于相位修正） | 同上 |

> 说明：
> - 对 `LP/HP/NO/BP/AP`，`<增益>` 字段仍必须占位（通常写 `0`），解析后强制归零。
> - 对 `LSC/HSC`，`<Q>` 字段与 AutoEq / Equalizer APO 一致（典型 Butterworth 搁架取 `0.70` / `0.71`）。
> - Crescendo 交互式 10 段 PEQ 调节范围为增益 `±12 dB`、Q `0.1~10.0`；校准导入允许增益 `-20.0~+12.0 dB`、Q `0.1~30.0` 以兼容 AutoEq 深度陷波，而由 GraphicEQ 自动拟合生成的 PEQ 段会限制在 `±12.0 dB`、Q `0.1~10.0` 内。

### 1.4 完整示例

```text
# Crescendo CEQ v1
name: Sennheiser HD 600 (AutoEq Rtings B&K 5128)
preamp: -6.1
sample_rate: 44100

filter: LSC 105 6.1 0.70
filter: PK 149 -1.4 1.07
filter: PK 67 1.1 2.95
filter: PK 3323 -1.7 4.53
filter: PK 1563 -1.2 2.32
filter: HSC 10000 1.9 0.70
filter: PK 4538 3.1 5.93
filter: PK 627 0.8 2.20
filter: PK 8224 1.0 3.86
filter: PK 3672 -1.3 6.00
```

---

## 2. 与成熟软件的兼容关系（优先直接兼容）

Crescendo **优先直接兼容**以下导出物，用户无需转换即可导入：

| 来源 | 文件名/扩展名 | 识别方式 | 处理 |
|---|---|---|---|
| **AutoEq ParametricEQ** | `*.txt`（如 `*ParametricEQ.txt`） | 含 `Preamp:` 或 `Filter N:` | 直接解析 `Preamp` + `Filter N: ON <TYPE> Fc <Hz> Gain <dB> Q <Q>` |
| **AutoEq / Equalizer APO GraphicEQ** | `*.txt`（如 `*GraphicEQ.txt`、`config.txt`） | 含 `GraphicEQ:` | 拟合为 ≤ 10 段 PEQ（或 31 段图示插值） |
| **Peace** | `*.txt` / `*.peace` | Equalizer APO 文本语法或 JSON | 文本直接解析；JSON 由转换工具转 `.ceq` |
| **原生 Crescendo 格式** | `*.ceq` | 含 `# Crescendo CEQ`、`filter:`、`graphic:` | 原生解析加载 |

---

## 3. 程序内部表示、频率范围与 GraphicEQ 拟合误差

解析完成后，校准被归一化为一个 `HeadphoneCalibration` 结构：

```text
name, device, preampDb, sampleRate,
graphicPoints: [ (freqHz, gainDb), ... ]        // 原始图示点（若未拟合）
filters:       [ (type, freqHz, gainDb, Q), ... ] // ≤ 10 个双二阶滤波器，按文件顺序
```

- **有效频率范围**：`20 Hz ~ 20000 Hz`（20Hz–20kHz）。标准 31 段图示采样点为 ISO 1/3 倍频程中心频率：`20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000 Hz`。
- **GraphicEQ / CSV 曲线拟合为 ≤ 10 段 PEQ**：
  - 转换工具 `convert_calibration` 默认将 `GraphicEQ` 与双列频率-增益 `CSV` 拟合为 **≤ 10 段 PEQ**（`PK` / `LSC` / `HSC` + `preamp` 偏置），采用**贪心峰值拾取（Greedy Peak-Picking，按半高带宽估算初始 Q）+ Levenberg-Marquardt 非线性最小二乘联合精调**。
  - 拟合误差（`preamp + 滤波器叠加响应` 与目标曲线在 20 Hz ~ 20 kHz 对数频率轴上的偏差）会以**最大误差（Max Error，dB）**与**均方根误差（RMS Error，dB）**的形式输出到控制台 stdout，并写入 `.ceq` 文件头注释（如 `# Fitted 10 PEQ bands from 127 graphic points (max_err=0.46 dB, rms_err=0.13 dB)`）。
  - 实测典型拟合精度：31 段平滑曲线最大误差约 `0.1~0.2 dB`（RMS `< 0.1 dB`）；127 点真实 AutoEq `Sennheiser HD 600 GraphicEQ.txt` 拟合 10 段 PEQ 最大误差 `0.46 dB`、RMS 误差 `0.13 dB`。
- **双二阶滤波器与采样率换算**：系数由 RBJ cookbook 公式计算，按实际输出采样率重新计算截止/中心角频率。`preamp` 在滤波器链前端应用，防止削波。
- **相位**：`PK/LSC/HSC/LP/HP` 均为最小相位双二阶；`AP`（全通）可独立修正相位。程序不读取外部相位曲线文件。

---

## 4. 容错与边界处理策略（规范强制统一）

Crescendo 与 `convert_calibration` 对异常校准文件遵循以下统一策略：

| 异常情形 | 处理策略 | 说明与日志/提示 |
|---|---|---|
| **必填字段缺失或语法非法** | **严格报错拒绝** | 以下情况判定为非法文件并拒绝导入（`convert_calibration` 返回退出码 `1` 并输出中文错误；播放器提示“无效的校准文件”）：<br>1. `Filter` 缺少 `Fc` 频率，或 `PK/LSC/HSC` 缺少 `Gain` / `Q`，或 `NO/BP/AP` 缺少 `Q`；<br>2. 原生 `filter:` 少于或多于 `type freq gain q` 4 个字段；<br>3. 未知滤波器类型（不在 `PK/LSC/HSC/LP/HP/NO/BP/AP` 及其别名中）；<br>4. `Preamp:` / `sample_rate:` 缺少数值或非数字，或 `sample_rate <= 0`；<br>5. `GraphicEQ:` 为空或频率/增益不成对，或空文件/无任何有效点与滤波器。 |
| **数值超出允许范围** | **钳制到边界 + 警告** | 1. 频率 `freq` 钳制到 `[20, 20000]` Hz；<br>2. 增益 `preamp` / `gain` 钳制到 `[-20.0, +12.0]` dB（`LP/HP/NO/BP/AP` 增益强制归 `0.0`）；<br>3. `Q` 钳制到 `[0.1, 30.0]`；<br>4. 每次钳制均向 stderr / 日志输出一条明确警告（含钳制后参数）。 |
| **滤波器数量超过 10 段** | **按 `|gain|` 优先截断保留前 10 段 + 警告** | Crescendo 校准 PEQ 最多支持 10 段。超过 10 段时，默认策略为**优先截断**：无增益类型（`LP/HP/NO/BP/AP`）优先保留，其余按增益绝对值 `|gain|` 从大到小选取最重要的前 10 段并**按原文件顺序输出**，同时向 stderr / 日志输出警告并在 `.ceq` 注释记录截断数。<br>转换工具另提供 `--overflow {top,truncate,refit,error}`：可改用顺序截断（`truncate`）、拟合合并为 ≤ 10 段（`refit`）或严格报错（`error`）。 |
| **禁用滤波器 (`OFF`)** | **跳过 + 警告** | Equalizer APO / Peace 中 `Filter N: OFF ...` 行会被跳过并打印警告；若全部被禁用导致无有效滤波器则按空校准报错。 |
| **GraphicEQ 曲线未覆盖 20~20kHz** | **最近端点外推 + 警告** | 如输入仅覆盖 `100~10000 Hz`，两端外推至 `20~20000 Hz` 并向 stderr 输出警告。 |

---

## 5. 程序如何识别、放置与导入加载

1. **设备放置目录**：
   - 首选存储卡目录：`E:\Crescendo\Calibration\`（`Paths::calibrationDir()` 默认在存在可写 `E:` 盘时使用 `E:/Crescendo/Calibration`）
   - 备选机身存储目录：`C:\Data\Crescendo\Calibration\`
   - 应用私有回退目录：`\Private\<UID>\Calibration\`
2. **支持扩展名**：`.ceq`、`.txt`（含 AutoEq `ParametricEQ.txt` / `GraphicEQ.txt`、Equalizer APO `config.txt`）、`.peace`。
3. **Crescendo 导入入口**：
   - 用户进入「**设置 / 音效 → 耳机校准 → 导入校准文件**」（`AppStrings::CalibrationImport`）浏览并直接选择 `.txt`（含 AutoEq `ParametricEQ.txt`）或 `.ceq` 文件；
   - 程序也会自动扫描上述 `Calibration\` 目录下的 `.ceq` / `.txt` / `.peace` 文件（按扩展名与内容关键字 `Preamp:` / `GraphicEQ:` / `Filter` / `# Crescendo CEQ` 探测）。
4. **生效链路**：`解码 → 重采样 → ReplayGain → 校准 / EQ → DRE → HRTF → 限幅器 → 输出`，支持一键开关（`关闭校准`）进行 A/B 对比试听。

---

## 6. 转换工具与附带真实 AutoEq 示例

对于 CSV、Peace JSON 或希望预先将 GraphicEQ 拟合为 ≤ 10 段 PEQ 的文件，使用 `tools/calib_convert/` 下的转换工具（支持命令行、Windows 双击交互及文件拖放）：

- 脚本：`tools/calib_convert/convert_calibration.py`（纯 Python 3 标准库）
- 独立可执行文件：`tools/calib_convert/convert_calibration.exe`（Windows 单文件 exe，无需安装 Python）
- 详细用法与自检见：`tools/calib_convert/README.md`

### 附带的真实 AutoEq 耳机示例文件（`tools/calib_convert/samples/`）

以下真实耳机校准数据取自开源项目 **AutoEq**（`jaakkopasanen/AutoEq`，**MIT License**），原文件与转换后 `.ceq` 均已随仓附带：

1. **Sennheiser HD 600（ParametricEQ）**
   - 原文件：`samples/Sennheiser_HD_600_ParametricEQ.txt` → `samples/Sennheiser_HD_600_ParametricEQ.ceq`
   - 来源 URL：`https://github.com/jaakkopasanen/AutoEq/blob/master/results/Rtings/Bruel%20%26%20Kjaer%205128%20over-ear/Sennheiser%20HD%20600/Sennheiser%20HD%20600%20ParametricEQ.txt`
   - 许可：MIT License（Copyright (c) 2018-2022 Jaakko Pasanen）
2. **Sony WH-1000XM4（ParametricEQ）**
   - 原文件：`samples/Sony_WH-1000XM4_ParametricEQ.txt` → `samples/Sony_WH-1000XM4_ParametricEQ.ceq`
   - 来源 URL：`https://github.com/jaakkopasanen/AutoEq/blob/master/results/Rtings/Bruel%20%26%20Kjaer%205128%20over-ear/Sony%20WH-1000XM4/Sony%20WH-1000XM4%20ParametricEQ.txt`
   - 许可：MIT License（Copyright (c) 2018-2022 Jaakko Pasanen）
3. **Sennheiser HD 600（GraphicEQ，127 点拟合 10 段 PEQ 示例）**
   - 原文件：`samples/Sennheiser_HD_600_GraphicEQ.txt` → `samples/Sennheiser_HD_600_GraphicEQ.ceq`
   - 来源 URL：`https://github.com/jaakkopasanen/AutoEq/blob/master/results/Rtings/Bruel%20%26%20Kjaer%205128%20over-ear/Sennheiser%20HD%20600/Sennheiser%20HD%20600%20GraphicEQ.txt`
   - 许可：MIT License（Copyright (c) 2018-2022 Jaakko Pasanen），拟合结果：10 段 PEQ，最大误差 `0.46 dB`，RMS 误差 `0.13 dB`。
