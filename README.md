<div align="center">

<img src="docs/images/logo.png" width="96" height="96" alt="GameScrcpy">

# GameScrcpy

**Windows 平台的安卓投屏与键位映射工具**

[![Release](https://img.shields.io/github/v/release/NuoRan/GameScrcpy?style=flat-square)](https://github.com/NuoRan/GameScrcpy/releases/latest)
[![CI](https://img.shields.io/github/actions/workflow/status/NuoRan/GameScrcpy/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/NuoRan/GameScrcpy/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/Windows%2010%20%2F%2011-x64-0078D4?style=flat-square)](#系统要求)

简体中文 | [English](README.en.md)

[下载](https://github.com/NuoRan/GameScrcpy/releases/latest) · [使用帮助](docs/README.md) · [更新日志](CHANGELOG.md) · [贡献指南](CONTRIBUTING.md)

</div>

GameScrcpy 将安卓手机的画面以低延迟投射到 Windows 电脑，并把键盘、鼠标和手柄的输入映射为手机上的触控操作。键位在投屏画面上直接编辑；需要条件判断或重复操作时，可以用蓝图或 TypeScript 编写逻辑。

GameScrcpy 2.x 的电脑端程序、手机端服务和通信协议均为重新实现，设计参考 [scrcpy](https://github.com/Genymobile/scrcpy)。

<p align="center">
  <img src="docs/images/keymap-editor.png" width="860" alt="键位编辑器">
</p>

## 功能概览

### 投屏

- 硬件解码，支持 H.264、H.265 和 AV1。
- 同步播放手机声音（Android 11 及以上）。
- 支持 USB、无线调试（配对码或二维码）和网络调试三种连接方式，视频可选 Wi-Fi 直连传输。
- 多台手机同时投屏，提供宫格视图和同步操作。
- 录制画面、声音和输入操作，可导出为 MP4，也可用于回放测试。
- 提供文件管理、应用管理、独立虚拟屏幕和端到端延迟测量。

### 键位映射

- 在投屏画面上直接放置、调整和试用键位。
- 内置点击、长按、连发、滑动、WASD 轮盘、视角、技能、方向轮盘、动作轮盘等组件。
- 每个游戏一套键位方案，切换前台游戏时自动切换方案。
- 支持 Xbox、PlayStation 和 Switch Pro 手柄。
- 键位方案可导出和导入；含逻辑和图片的方案可整体打包。

### 逻辑与自动化

- **蓝图**：以方块和连线编写逻辑，保存时编译为 JavaScript。
- **TypeScript**：与蓝图可以互相调用，公共函数可放入函数库共享。
- **识图**：在手机画面中查找图片和颜色，使用 Windows 内置 OCR 识别文字。
- **任务**：按计划或手动运行的自动化流程。
- **调试**：断点、单步执行和变量查看，可用录像回放代替真机。
- **命令行工具 `gs`**：创建方案、类型检查和回放测试；`gs device` 还能不投屏地操作手机（列设备、截图、安装、推拉文件、shell、logcat、电量、录像、无窗口会话），都支持 `--json`。

### 扩展

- 扩展包（`.gsext`）可提供主题、画面滤镜、键位方案、逻辑、原生插件、设备支持、界面语言和 AI 模型服务。
- 扩展按需授予权限，支持签名和发布者校验；受限的原生扩展在独立进程中运行。
- 支持整合包（`.gsbundle`）批量安装、更新检查和故障排查。
- GameScrcpy 本身不附带扩展。开发方法见 [扩展开发指南](docs/extensions/README.md)。

### AI 辅助

- **AI 小助手**：根据当前编辑的内容协助编写蓝图、解释方块和排查连接问题。使用用户自己的 OpenAI 或 Anthropic 兼容接口，密钥保存在 Windows 凭据管理器中。
- **本地 MCP 服务**：供 Claude、Cursor 等工具读写方案和蓝图、运行测试和查看录像。

### 其他

- **伴侣应用**（可选，安装在手机上）：在手机上显示光标和键位提示，支持从电脑键盘输入文字。
- 深色与浅色主题、命令面板（Ctrl+K）、自定义快捷键。
- 内置图文帮助（F1）和新手引导；界面支持简体中文和英文，可通过语言包扩展增加其他语言。

### 实验性功能

- **AOA 触控**：手机将电脑识别为 USB 触摸屏，无需开启 USB 调试。
- **触控盒**：由扩展提供的硬件模拟手机的触摸屏和键盘。ESP32 触控盒在独立项目 [GameScrcpy-ESP32](https://github.com/NuoRan/GameScrcpy-ESP32) 中发布。
- **采集卡**：使用 HDMI 采集卡作为画面来源。
- **手柄直通**：将手柄直接交给游戏处理。

## 界面截图

| 设备页 | 投屏窗口 |
|:---:|:---:|
| <img src="docs/images/devices.png" alt="设备页" width="420"> | <img src="docs/images/mirror.png" alt="投屏窗口" width="420"> |
| **键位编辑器** | **蓝图编辑器** |
| <img src="docs/images/keymap-editor.png" alt="键位编辑器" width="420"> | <img src="docs/images/blueprint.png" alt="蓝图编辑器" width="420"> |

## 系统要求

| 项目 | 要求 |
|:--|:--|
| 操作系统 | Windows 10 或 Windows 11，64 位 |
| 显卡 | 建议支持 Direct3D 11；没有可用显卡时改用处理器解码和绘制，性能会下降 |
| 手机 | Android 9 及以上；声音和无线配对需要 Android 11 及以上 |
| 连接 | USB 数据线，或与电脑位于同一局域网 |

## 安装

从 [Releases](https://github.com/NuoRan/GameScrcpy/releases/latest) 下载以下任一文件：

| 发布形式 | 文件名 | 说明 |
|:--|:--|:--|
| 安装包 | `GameScrcpy-<版本>-setup.exe` | 为当前用户安装，无需管理员权限。数据保存在 `%APPDATA%\GameScrcpy`，卸载时保留。 |
| 便携版 | `GameScrcpy-<版本>-portable.zip` | 解压后运行 `GameScrcpy.exe`。数据保存在程序目录下的 `data` 文件夹。 |

两种发布形式均已包含 adb 和运行库，无需另行安装 Android SDK 或 Visual C++ 运行库。

> [!NOTE]
> 程序目前没有代码签名。首次运行时如出现“Windows 已保护你的电脑”，请选择“更多信息”，再选择“仍要运行”。

## 快速开始

1. 在手机上开启“开发者选项”和“USB 调试”。首次启动时的引导会按手机品牌给出具体步骤。
2. 用 USB 数据线连接手机，并在手机上允许 USB 调试。
3. 在“设备”页选择手机，点击“投屏”。
4. 在投屏窗口的工具栏中打开“编辑键位”，将组件拖到游戏按钮上并设置按键。
5. 按 F1 查看完整的使用帮助。

## 文档

| 文档 | 说明 |
|:--|:--|
| [使用帮助](docs/README.md) | 连接、投屏、键位、方案、脚本、扩展和常见问题；与程序内 F1 帮助相同 |
| [脚本接口参考](sdk/docs/README.md) | 蓝图和 TypeScript 可用的全部接口 |
| [扩展开发指南](docs/extensions/README.md) | 扩展清单、逻辑与原生接口、测试、签名和发布 |
| [架构概览](docs/architecture.md) | 各模块的职责与关系 |
| [通信协议](protocol/SPEC.md) | 电脑端与手机端之间的协议规范 |
| [更新日志](CHANGELOG.md) | 各版本的变更 |

## 从源码构建

需要 Windows 10/11 x64、Visual Studio 2022（MSVC）、Qt 6.12（msvc2022_64）、CMake 3.28 及以上和 Python 3.10 及以上；构建手机端还需要 JDK 17 和 Android SDK。所有第三方依赖都随仓库提供，构建过程不联网。

```powershell
$env:GS_QT_DIR = 'C:\Qt\6.12.1\msvc2022_64'
. .\tools\dev-env.ps1
cmake --workflow --preset msvc-debug
```

产物位于 `build/msvc-debug/bin`。构建预设、手机端构建、测试和代码约定见 [贡献指南](CONTRIBUTING.md)。

## 参与贡献

欢迎提交问题和合并请求。提交前请阅读 [贡献指南](CONTRIBUTING.md) 和 [行为准则](CODE_OF_CONDUCT.md)。较大的改动请先在 Issue 中讨论。

## 支持

- **问题反馈**：[GitHub Issues](https://github.com/NuoRan/GameScrcpy/issues)。请附上“设置 > 关于 > 诊断包 > 导出…”生成的文件。
- **安全问题**：请按 [SECURITY.md](SECURITY.md) 私下报告，不要公开提交。
- **交流群**：QQ 762961615
- **赞助**：GameScrcpy 免费且开源，可通过 [爱发电](https://afdian.com/a/GameScrcpy) 支持项目开发。

## 许可证

GameScrcpy 以 [Apache License 2.0](LICENSE) 发布。

## 致谢

- [scrcpy](https://github.com/Genymobile/scrcpy)：GameScrcpy 的设计参考。
- [QtScrcpy](https://github.com/barry-ran/QtScrcpy)：GameScrcpy 1.x 基于此项目开发。
- 使用的第三方组件及其版本和许可证见 [third_party/README.md](third_party/README.md)，程序内见“设置 > 关于 > 开源许可”。
