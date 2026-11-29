<div align="center">

<img src="docs/images/logo.png" width="88" height="88" alt="GameScrcpy">

# GameScrcpy

**用键盘、鼠标和手柄，在 Windows 上玩安卓手机游戏**

低延迟投屏 · 键位直接摆在画面上 · 蓝图与 TypeScript 写逻辑 · 识图与自动化任务

[![Release](https://img.shields.io/github/v/release/NuoRan/GameScrcpy?style=flat-square&label=%E7%89%88%E6%9C%AC&color=FF6B3D)](https://github.com/NuoRan/GameScrcpy/releases/latest) [![Downloads](https://img.shields.io/github/downloads/NuoRan/GameScrcpy/total?style=flat-square&label=%E4%B8%8B%E8%BD%BD&color=4C8DFF)](https://github.com/NuoRan/GameScrcpy/releases) [![CI](https://img.shields.io/github/actions/workflow/status/NuoRan/GameScrcpy/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/NuoRan/GameScrcpy/actions/workflows/ci.yml) [![License](https://img.shields.io/badge/%E8%AE%B8%E5%8F%AF%E8%AF%81-Apache%202.0-2DD4BF?style=flat-square)](LICENSE) [![Platform](https://img.shields.io/badge/Windows%2010%20%2F%2011-x64-0078D4?style=flat-square)](#下载与系统要求)

[**下载最新版**](https://github.com/NuoRan/GameScrcpy/releases/latest) · [使用帮助](docs/README.md) · [更新日志](CHANGELOG.md) · [English](README.en.md)

</div>

<br>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/hero-dark.webp">
  <img src="docs/images/hero-light.webp" alt="GameScrcpy 的设备页与投屏窗口">
</picture>

<br>

GameScrcpy 把安卓手机的画面低延迟地投到 Windows 电脑上，再把键盘、鼠标和手柄的操作变成手机上的触控。键位在投屏画面上直接摆放、绑键、试玩；需要判断或重复的操作，用蓝图或 TypeScript 写成逻辑，配合识图和任务自动完成。免费，开源。

## 为什么选 GameScrcpy

<table>
<tr>
<td width="50%" valign="top">

**快而清晰**<br>
硬件解码 H.264、H.265 与 AV1，声音同步播放；端到端延迟可以在投屏窗口里随时实测。

</td>
<td width="50%" valign="top">

**键位就摆在画面上**<br>
把组件拖到游戏按钮上、按一下键就绑好，当场试玩。每款游戏一套方案，切到哪个游戏就用哪套。

</td>
</tr>
<tr>
<td width="50%" valign="top">

**会思考的键位**<br>
连发、连招、找图点击：用蓝图连方块，或者直接写 TypeScript，两者可以互相调用，带断点调试。

</td>
<td width="50%" valign="top">

**开放，可扩展**<br>
扩展包可以加主题、滤镜、方块和设备支持；AI 小助手帮你写逻辑，本地 MCP 服务让 Claude、Cursor 直接读写方案。

</td>
</tr>
</table>

## 功能

### 投屏

<img src="docs/images/mirror.webp" alt="投屏窗口">

- USB、无线调试（扫码或配对码）和网络调试三种连接；视频可走 Wi-Fi 直连，投屏中也能切换连接方式。
- 同一个 Wi-Fi 下开着无线调试的手机会出现在“附近的手机”里，点一下就能配对。
- 工具栏由小组件拼成：截图、录制、音量、旋转、息屏、视角锁定、延迟测试等三十来个，自己挑、自己排。
- 多台手机同时投屏，宫格查看，一台带着其他几台同步操作。
- 录制画面、声音和操作，导出 MP4，或者拿来给逻辑做回放测试。

### 编辑方案：画面 · 逻辑 · 识图

<img src="docs/images/editor.webp" alt="编辑方案的画面视图">

- 一个编辑器三种模式：画面里摆键位，逻辑里写蓝图和代码，识图里框模板、取颜色。
- 内置点击、长按、连发、滑动、WASD 轮盘、视角、技能、方向轮盘、动作轮盘等组件；拖进画面后就地绑键。
- 键位冲突一眼看到，一键改键；没有手机在投屏时，用这款游戏上次的画面照样能编辑。
- 支持 Xbox、PlayStation 和 Switch Pro 手柄，可以映射成键位，也可以直通给游戏。

### 逻辑与识图

<img src="docs/images/logic.webp" alt="逻辑视图：蓝图与代码">

- **蓝图**：每个按键一个文件，方块和连线写逻辑；在连线上插入方块会自动接好前后。
- **TypeScript**：与蓝图互相调用，代码函数上能看到被哪些蓝图用到。
- **调试**：断点、单步、变量与监视，状态机运行时亮出当前状态；在编辑器里录一段，直接在录像上试跑。
- **识图**：在画面里找图、找颜色、识别文字；测试没找到时会告诉你最接近的一处有多像。

<img src="docs/images/vision.webp" alt="识图模式">

### 设备与多台手机

<img src="docs/images/devices.webp" alt="设备页">

- 正在投屏的手机占据主位：实时画面、延迟、帧率与码率走势、当前方案一目了然。
- 连接时显示每一步的进度，出错时直接给出修复办法，例如“改用 1080p 再连”。
- 每台手机可以单独设置画质、声音和操作方式，其余跟随全局。
- 不投屏也能打开应用和文件：装应用、推拉文件、在独立显示器上运行。

### 任务与自动化

<img src="docs/images/task-runs.webp" alt="任务的运行记录">

- 任务按计划或手动运行逻辑，可以指定在哪几台手机上跑、运行期间用哪套方案。
- 每次运行的每一步都有记录和当时的画面；点一步就能在逻辑里打开它。
- 命令行工具 `gs` 可以创建方案、做类型检查和回放测试，还能不投屏地操作手机，输出都支持 `--json`。

### AI 小助手与 MCP

<img src="docs/images/assistant.webp" alt="AI 小助手窗口">

- 根据你正在编辑的方案和蓝图，帮你写逻辑、解释方块、排查连接问题；只读操作自动执行，要改东西先问你，改完可以撤销。
- 在对话里直接切换模型、深度思考和上下文长度；使用你自己的 OpenAI 或 Anthropic 兼容接口，密钥存在 Windows 凭据管理器里。
- 本地 MCP 服务让 Claude Desktop、Cursor 等工具读写方案、运行测试、查看录像；外部 AI 写的草稿先预览，再决定是否采用。

### 外观

<img src="docs/images/themes.webp" alt="深色与浅色主题，蓝色与中性样式">

- 深色与浅色两种主题，蓝色与中性两种样式；窗口背后的光每次打开都不一样，缓缓流动。
- 降低透明度、减少动效可以跟随 Windows，也可以单独开关。
- 标题栏的全局搜索（Ctrl K）一起搜命令、设置、方案、手机和帮助；删除、恢复默认都能撤销。

### 更多

- **扩展**：扩展包（`.gsext`）可以提供主题、画面滤镜、键位方案、逻辑方块、原生插件、设备支持、界面语言和 AI 模型服务；按需授权，支持签名校验。开发方法见 [扩展开发指南](docs/extensions/README.md)。
- **伴侣 App**（可选，装在手机上）：在手机上显示光标和键位提示条，快捷开关与电脑双向同步。
- **实验性功能**：AOA 触控（不用开 USB 调试）、HDMI 采集卡作为画面来源、ESP32 触控盒（见 [GameScrcpy-ESP32](https://github.com/NuoRan/GameScrcpy-ESP32)）。
- **帮助**：程序内置图文帮助（F1 直接打开当前页对应的文章）和分章节的导览；界面支持简体中文和英文。

## 快速开始

1. 在手机上打开“开发者选项”和“USB 调试”。第一次启动时，引导会按手机品牌告诉你具体怎么做。
2. 用数据线连接手机，在手机上允许 USB 调试，然后在“设备”页点“投屏”。
3. 在投屏窗口的工具栏里点“编辑键位”，把组件拖到游戏按钮上、按下要用的键，保存即可。

更多内容见 [使用帮助](docs/README.md)，或在程序里按 F1。

## 下载与系统要求

从 [Releases](https://github.com/NuoRan/GameScrcpy/releases/latest) 下载：

| 文件 | 说明 |
|:--|:--|
| `GameScrcpy-<版本>-setup.exe` | **安装包（推荐）**。为当前用户安装，不需要管理员权限；装在旧版本上面就是升级。 |
| `GameScrcpy-<版本>-portable.zip` | **便携版**。解压后运行 `GameScrcpy.exe`，数据保存在旁边的 `data` 文件夹。 |

两种都自带 adb 和运行库，不用另装 Android SDK 或 Visual C++ 运行库。

| 项目 | 要求 |
|:--|:--|
| 系统 | Windows 10 或 Windows 11，64 位 |
| 显卡 | 建议支持 Direct3D 11；没有可用显卡时改用处理器解码和绘制，性能会下降 |
| 手机 | Android 9 及以上；声音和无线配对需要 Android 11 及以上 |
| 连接 | USB 数据线，或与电脑在同一局域网 |

> [!NOTE]
> 程序暂时没有代码签名。第一次运行时如果出现“Windows 已保护你的电脑”，点“更多信息”，再点“仍要运行”。

## 文档

| 文档 | 内容 |
|:--|:--|
| [使用帮助](docs/README.md) | 连接、投屏、键位、方案、逻辑、扩展与常见问题，与程序内的 F1 帮助相同 |
| [脚本接口参考](sdk/docs/README.md) | 蓝图和 TypeScript 能用的全部接口 |
| [扩展开发指南](docs/extensions/README.md) | 扩展清单、逻辑与原生接口、测试、签名与发布 |
| [架构概览](docs/architecture.md) | 各个模块做什么、怎么配合 |
| [通信协议](protocol/SPEC.md) | 电脑端与手机端之间的协议 |
| [更新日志](CHANGELOG.md) | 每个版本的变化 |

## 从源码构建

需要 Windows 10/11 x64、Visual Studio 2022（MSVC）、Qt 6.12（msvc2022_64）、CMake 3.28 及以上和 Python 3.10 及以上；构建手机端还需要 JDK 17 和 Android SDK。第三方依赖全部随仓库提供，构建过程不联网。

```powershell
$env:GS_QT_DIR = 'C:\Qt\6.12.1\msvc2022_64'
. .\tools\dev-env.ps1
cmake --workflow --preset msvc-debug
```

产物在 `build/msvc-debug/bin`。构建预设、手机端构建、测试与代码约定见 [贡献指南](CONTRIBUTING.md)。

## 参与与支持

- **问题反馈**：[GitHub Issues](https://github.com/NuoRan/GameScrcpy/issues)。请附上“设置 › 关于 › 诊断包 › 导出…”生成的文件。
- **贡献代码**：先读 [贡献指南](CONTRIBUTING.md) 和 [行为准则](CODE_OF_CONDUCT.md)；较大的改动请先开 Issue 讨论。
- **安全问题**：按 [SECURITY.md](SECURITY.md) 私下报告，不要公开提交。
- **交流群**：QQ 762961615
- **赞助**：GameScrcpy 免费且开源，可以通过 [爱发电](https://afdian.com/a/GameScrcpy) 支持开发。

## 许可证与致谢

GameScrcpy 以 [Apache License 2.0](LICENSE) 发布。

- [scrcpy](https://github.com/Genymobile/scrcpy)：GameScrcpy 的设计参考。
- [QtScrcpy](https://github.com/barry-ran/QtScrcpy)：GameScrcpy 1.x 基于此项目开发。
- 第三方组件及其版本和许可证见 [third_party/README.md](third_party/README.md)，程序内见“设置 › 关于 › 开源许可”。
