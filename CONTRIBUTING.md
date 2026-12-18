# 参与共建

Crescendo 是一个面向 2008 年 Nokia 5800 XpressMusic 的开源项目。无论你是否写过代码，都有办法参与。

## 维护者

| 维护者 | 分工 |
| --- | --- |
| [@Rain5170](https://github.com/Rain5170) | 模块编写、功能实现、测试 |
| [@badgateway-ymck](https://github.com/badgateway-ymck) | 代码提交、性能优化、UI 设计、Debug |

Pull Request 由维护者审核后合并。

## 四种参与方式

| 方式 | 适合谁 | 怎么做 |
| --- | --- | --- |
| 真机测试 | 手边有 5800 XM | 按 [DEVICE_CHECKLIST.md](docs/DEVICE_CHECKLIST.md) 逐项核对，以 Issue 反馈结果 |
| 反馈问题 | 任何使用者 | 提交 Issue，附上机型、固件版本与日志 |
| 改进代码 | 会 C++ / Python 的开发者 | Fork 仓库，提交 Pull Request |
| 贡献素材 | 设计或音频爱好者 | 主题配色、图标、耳机校准曲线 |

## 反馈问题

提交 Issue 前请先搜索已有问题，避免重复。一个新的 Bug 报告需包含：

- **机型与固件**：如 Nokia 5800 XM，固件 60.0.003
- **安装包**：自签名版还是未签名版
- **复现步骤**：按顺序写清楚做了什么
- **预期与实际**：期望发生什么，实际发生什么
- **日志**：手机上的 `C:\Data\Crescendo\crescendo.log`，用文件管理复制出来附在 Issue 里

仓库带有 Issue 模板，新建 Issue 时选择 Bug report 会自动填入上述结构。

## 提交代码

### 开发环境

- 桌面验证：Qt 4.8.7 + MinGW，运行 `build_desktop.bat`
- Symbian 构建：Qt SDK 1.1.4，GCCE 4，运行 `build_symbian.bat`
- 源码路径须为纯 ASCII，含中文会导致 Symbian Perl 工具链失败

环境配置细节见 [docs/BUILD.md](docs/BUILD.md)。

### 代码约束

这个项目有几条硬性约束，修改前请留意：

1. **不引入线程**。GUI、解码、扫描、分析共用一个事件循环，通过 `QTimer` 时间片与 `AudioEngine::audioStarved()` 协作。引入 `QThread` 或 `RThread` 会破坏 Symbian 上的稳定性。
2. **C++03 标准**。编译参数为 `-std=gnu++98`，不使用 C++11 特性。源文件统一 UTF-8 无 BOM，LF 换行。
3. **音频路径禁用浮点**。DSP 与解码模块的全部运算须为定点整数，ARM11 没有浮点单元。
4. **固定能力集**。Symbian 构建只用 `ReadUserData WriteUserData UserEnvironment LocalServices` 四项能力，不新增。
5. **安装包分离**。Qt 运行库（Release 中的 `01_qt_runtime.sis`）不并入主程序 `.sis`。

### 提交流程

1. Fork 仓库并克隆到本地：
   ```bash
   git clone https://github.com/<你的用户名>/crescendo.git
   ```
2. 新建分支：
   ```bash
   git checkout -b fix/简短描述
   ```
3. 修改代码，运行相关单元测试：
   ```bash
   cd tests/unit
   qmake tst_dsp.pro && mingw32-make release
   release\tst_dsp.exe
   ```
4. 提交改动，说明写清做了什么、为什么：
   ```bash
   git commit -m "修复低速节拍情绪分析的能量包络截断"
   ```
5. 推送并创建 Pull Request：
   ```bash
   git push origin fix/简短描述
   ```
6. 在 GitHub 页面点击 **Compare & pull request**，按模板填写。

### 联合署名

若一次提交由两人共同完成，在提交信息末尾加一行 `Co-authored-by`，GitHub 会在提交记录中同时显示两位作者。以本仓库为例：

```bash
git commit -m "修复低速节拍情绪分析

Co-authored-by: badgateway-ymck <369925825+badgateway-ymck@users.noreply.github.com>"
```

邮箱须是对方 GitHub 账号绑定的邮箱，或该账号的 noreply 地址，否则不会生成头像链接。项目维护者的对应地址见 [README_TUTORIAL.md](docs/README_TUTORIAL.md)。

### Pull Request 要求

- 一个 PR 只做一件事，混杂多个改动的 PR 会要求拆分
- 新功能须附带单元测试，现有测试须全部通过
- 涉及界面的改动须附截图
- 提交信息使用中文或英文均可，说明动机而非罗列文件名

## 贡献素材

- **主题配色**：在 `src/ui/Theme.cpp` 中定义，需同时适配横竖屏与 Metro / Walkman 两套风格
- **图标**：Qt 自绘路径，在 `src/ui/Icons.cpp` 中，须为矢量路径而非位图
- **耳机校准曲线**：用 `tools/calib_convert/` 下的脚本把 AutoEq 的 ParametricEQ.txt 转为 `.ceq`，放在 `tools/calib_convert/samples/`

提交素材类 PR 时请说明来源与授权，涉及第三方版权的素材不予合并。

## 行为准则

保持友善与专业。技术讨论对事不对人，不同意见以代码和测试结果说话。

## 许可

提交贡献即表示你同意将贡献内容以 [GPL-2.0](LICENSE) 授权。
