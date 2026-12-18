# README 与发布教程

本文件说明 README 的设计思路、已填入的仓库信息，以及带联合署名的完整发布流程。

## 一、README 设计说明

README 参照 DiscImageStudio 的排版风格，结构如下：

| 区块 | 内容 | 位置 |
| --- | --- | --- |
| 头部 | 居中图标、标题、一句话定位、七个徽章 | 文件开头 |
| 这是什么 | 两段背景介绍 + 五行功能表 | 徽章下方 |
| 界面 | Cover Flow 与情绪地图各一张横屏大图，四张竖屏小图，折叠区八张 | 中部 |
| 下载与安装 | 三行安装表 | 界面之后 |
| 为什么是定点 | 四条技术要点 | 安装之后 |
| 从源码构建 | 目录树、桌面与 Symbian 两种构建 | 下部 |
| 测试 | 单元测试与静态校验结果 | 构建之后 |
| 作者 | 两位维护者的头像、主页链接与分工 | 末尾 |
| 参与共建 | 四种参与方式，指向 CONTRIBUTING.md | 末尾 |
| 许可 | GPL-2.0 与第三方声明 | 末尾 |

横屏截图用的是 `640x360_metro_dark_coverflow.png` 与 `640x360_walkman_light_moodmap.png`，两张都以宽度 720 显示，在 GitHub 页面上横向铺满。

贡献者徽章写的是固定的 `contributors 2`：GitHub 的 contributors API 只统计提交作者，不统计 `Co-authored-by`，所以动态徽章对当前仓库只会显示 1。作者区仍会列出两位维护者；以后增加维护者时，手动改徽章里的数字。

最后一枚紫色 `Vibe Coding` 徽章用来标注项目的开发方式，链接到 GitHub 的 [vibe-coding 话题页](https://github.com/topics/vibe-coding)；仓库 About 的 Topics 中也已加入 `vibe-coding`。

## 二、已填入的仓库信息

以下信息已写入文件，推送前无需再改：

| 项目 | 值 |
| --- | --- |
| 仓库地址 | `https://github.com/Rain5170/crescendo` |
| README 最新版本徽章、贡献者徽章 | `Rain5170/crescendo` |
| 维护者 | Rain5170、badgateway-ymck |
| 发布标签 | `v2.1` |
| 首发提交作者 | Rain5170 |
| 联合署名 | badgateway-ymck |

若以后更换账号或仓库名，在 `README.md` 中搜索 `Rain5170/crescendo`，把本教程中出现的地址一并替换。

## 三、带联合署名的发布流程

### 准备工作

1. 安装 Git（<https://git-scm.com/download/win>），默认选项即可。
2. 用 **Rain5170** 账号登录 GitHub，新建空仓库：右上角 **+** → **New repository**，名称填 `crescendo`，选 **Public**，**不要**勾选 Add a README / .gitignore / license，点 Create repository。
3. 记下仓库地址：`https://github.com/Rain5170/crescendo.git`。

### 设置提交身份

本次由 Rain5170 推送。打开 Git Bash 执行以下命令：

```bash
git config --global user.name "Rain5170"
git config --global user.email "369352512+Rain5170@users.noreply.github.com"
```

两个账号的 GitHub noreply 地址如下：

| 账号 | 邮箱 |
| --- | --- |
| Rain5170 | `369352512+Rain5170@users.noreply.github.com` |
| badgateway-ymck | `369925825+badgateway-ymck@users.noreply.github.com` |

提交前到 GitHub 右上角头像 → **Settings → Emails** 核对地址是否一致。若列表中显示的格式不同（早期账号可能是用户名开头的格式），以设置页为准，替换上面的命令与下面的联合署名行。邮箱不一致时提交仍能推送，但 GitHub 不会把提交关联到账号头像。

### 创建首次提交并署名

1. 用资源管理器进入 `crescendo-github` 文件夹，空白处右键选 **Open Git Bash here**。
2. 初始化仓库并添加文件：
   ```bash
   git init
   git add .
   ```
3. 创建提交。作者是执行命令的 Rain5170，提交信息末尾用 `Co-authored-by` 挂上 badgateway-ymck：
   ```bash
   git commit -m "Crescendo v2.1：面向 Nokia 5800 XM 的音乐播放器

   Co-authored-by: badgateway-ymck <369925825+badgateway-ymck@users.noreply.github.com>"
   ```
   注意 `Co-authored-by:` 须另起一行，前面留一个空行，行首顶格。
4. 检查署名：
   ```bash
   git log -1
   ```
   输出中应有 `Author: Rain5170 <369352512+Rain5170@users.noreply.github.com>` 与 `Co-authored-by: badgateway-ymck <...>` 两行。

### 推送到 GitHub

```bash
git branch -M main
git remote add origin https://github.com/Rain5170/crescendo.git
git push -u origin main
```

首次推送会弹出 GitHub 登录窗口，点 **Sign in with your browser** 授权。推送完成后刷新仓库页面，README 顶部的截图、徽章与末尾的作者区会自动显示。

### 把 badgateway-ymck 设为协作者

1. 打开仓库页 **Settings → Collaborators**（部分界面显示为 **Collaborators and teams**）。
2. 点 **Add people**，输入 `badgateway-ymck`，权限选 **Write**，确认添加。
3. 对方在 GitHub 通知或邮箱里接受邀请后，即可直接向仓库推送分支。未接受前，对方可以用 Fork + Pull Request 的方式参与，流程相同。

### 上传安装包到 Release

1. 仓库页面右侧点 **Releases → Create a new release**。
2. Choose a tag 填 `v2.1`，点 **Create new tag**。
3. Release title 填 `Crescendo v2.1`。
4. 描述框粘贴：
   ```
   Crescendo v2.1：面向 Nokia 5800 XpressMusic（Symbian^1，Qt 4.7.3）的音乐播放器。安装包内版本号为 2.1.0。

   安装顺序：
   1. 先装 01_qt_runtime.sis（已装可跳过）
   2. 再装主程序，二选一：
      - 未破解机：02_crescendo_v2.1_selfsigned.sis
      - 破解机：  02_crescendo_v2.1_unsigned.sis

   音乐文件放 E:\Music 或 E:\Sounds。详细说明见仓库 README。

   作者
   - @Rain5170：模块编写、功能实现、测试
   - @badgateway-ymck：代码提交、性能优化、UI 设计、Debug
   ```
5. GitHub 会把中文资源名替换成点号，两个中文主程序包会变成同一个名字而无法同时上传。请把 `Crescendo_v2.1_性能优化版` 文件夹里的三个 `.sis` 各复制一份并改成下面的英文名，再拖入附件区（文件内容不变）：
   - `01_qt_runtime.sis` ← `01_必备运行库_qt.sis`
   - `02_crescendo_v2.1_selfsigned.sis` ← `02_安装主程序_未破解机_自签名_Crescendo_v2.1.sis`
   - `02_crescendo_v2.1_unsigned.sis` ← `02_安装主程序_破解机_未签名_Crescendo_v2.1.sis`
   等待上传完成后点 **Publish release**。

## 四、共创署名的几种做法

这次首发提交用第一种：作者 Rain5170，联合署名 badgateway-ymck。后续协作按情况选择：

**情形一：两人共同完成一次提交**

用上文第三节的 `Co-authored-by` 格式，提交信息末尾加一行。若由 badgateway-ymck 推送，先切换提交身份：

```bash
git config user.name "badgateway-ymck"
git config user.email "369925825+badgateway-ymck@users.noreply.github.com"
git commit -m "优化 Cover Flow 滚动时的封面缩放

Co-authored-by: Rain5170 <369352512+Rain5170@users.noreply.github.com>"
```

GitHub 会在提交记录与仓库贡献者列表中同时显示两人。

**情形二：对方通过 Fork 提交 Pull Request**

对方 Fork 仓库，改动后向你提 PR，你合并。GitHub 会自动把这次提交记在对方名下，无需额外署名。这是开源社区最常见的协作方式。

**情形三：对方没有 GitHub 账号**

在仓库根目录新建 `CREDITS.md`，列出参与者与其贡献，例如：

```markdown
# 参与者

- **张三** — 界面设计、Walkman 主题配色
- **李四** — 真机测试、问题反馈
```

## 五、发布后核对

- README 中的截图与作者头像正常显示
- 头部 Vibe Coding 徽章正常显示，About 的 Topics 包含 `vibe-coding`
- 头部徽章显示版本 `v2.1`，贡献者徽章显示 `2`（GitHub 的 contributors API 不计联合署名，所以该徽章为静态数字）
- Release 页面显示三个 `.sis` 附件，文件名与 README 下载表一致
- 页面右侧 About 栏显示 GPL-2.0 标签
- 点开提交记录，作者行显示 Rain5170 与 badgateway-ymck 两个头像
- **Settings → Collaborators** 中 badgateway-ymck 已接受邀请
- New issue 页面出现 Bug 报告与功能建议两个模板按钮
- New pull request 页面自动填入 PR 模板

## 六、可选的后续完善

- **About 栏**：简介和 Topics 已设置（`symbian`、`nokia-5800`、`qt`、`music-player`、`embedded`、`dsp`、`vibe-coding`）；以后需要调整时点齿轮图标修改
- **Social preview**：Settings → General → Social preview 上传一张 1280×640 的横图，分享链接时显示预览卡片
- **Star History**：DiscImageStudio 底部的星标曲线图来自 <https://www.star-history.com>，仓库积累一定星标后可加入 README

## 七、常见问题

**推送时提示 Authentication failed**
GitHub 不再接受账号密码。重新执行 `git push`，在弹窗中用浏览器授权；或在 GitHub → Settings → Developer settings → Personal access tokens 生成 token，推送时当密码填入。

**git log 里看不到 Co-authored-by**
通常是格式问题。该行须在提交信息正文中另起一行，行首顶格，冒号后有一个空格。若提交信息只有一行，用 `git commit --amend` 打开编辑器补上。

**中文文件名显示为乱码**
执行 `git config --global core.quotepath false`，仅影响显示，文件本身不受影响。

**为什么贡献者徽章显示固定的 2？**
GitHub 的 contributors API 只统计提交作者，不统计 `Co-authored-by`，shields.io 的动态徽章只会显示 1。README 改用静态 `contributors 2`；提交页的联合作者、README 末尾的作者区和 GitHub 的贡献者页仍会显示两人。

**修改 README 后重新推送**

```bash
git add README.md
git commit -m "更新 README"
git push
```
