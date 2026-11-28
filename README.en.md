<div align="center">

<img src="docs/images/logo.png" width="96" height="96" alt="GameScrcpy">

# GameScrcpy

**Android screen mirroring and key mapping for Windows**

[![Release](https://img.shields.io/github/v/release/NuoRan/GameScrcpy?style=flat-square)](https://github.com/NuoRan/GameScrcpy/releases/latest)
[![CI](https://img.shields.io/github/actions/workflow/status/NuoRan/GameScrcpy/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/NuoRan/GameScrcpy/actions/workflows/ci.yml)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/Windows%2010%20%2F%2011-x64-0078D4?style=flat-square)](#requirements)

[简体中文](README.md) | English

[Download](https://github.com/NuoRan/GameScrcpy/releases/latest) · [User guide](docs/README.md) · [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.en.md)

</div>

GameScrcpy mirrors an Android phone to a Windows PC with low latency and maps keyboard, mouse and gamepad input to touches on the phone. Key mappings are edited directly on the mirrored picture. When a mapping needs conditions or repeated actions, its logic can be written as a blueprint or in TypeScript.

The PC application, the phone-side server and the protocol of GameScrcpy 2.x are new implementations whose design draws on [scrcpy](https://github.com/Genymobile/scrcpy).

<p align="center">
  <img src="docs/images/keymap-editor.png" width="860" alt="Key mapping editor">
</p>

## Features

### Mirroring

- Hardware decoding of H.264, H.265 and AV1.
- Phone audio played on the PC (Android 11 and later).
- USB, wireless debugging (pairing code or QR code) and network debugging connections, with optional Wi-Fi direct video transport.
- Several phones at once, with a grid view and synchronized input.
- Recording of picture, audio and input, exported as MP4 or replayed for testing.
- File and app management, apps on a separate virtual display, and end-to-end latency measurement.

### Key mapping

- Keys placed, adjusted and tried out directly on the mirrored picture.
- Built-in components including tap, long press, turbo, swipe, WASD stick, camera, skill, direction wheel and action wheel.
- One profile per game, switched automatically when the game in the foreground changes.
- Xbox, PlayStation and Switch Pro controllers.
- Profiles can be exported and imported; a profile with logic and images can be packed as a whole.

### Logic and automation

- **Blueprints**: logic built from blocks and wires, compiled to JavaScript on save.
- **TypeScript**: code and blueprints can call each other, and shared functions live in a function library.
- **Vision**: image and color search on the phone's screen, and text recognition with the OCR built into Windows.
- **Tasks**: automations that run on a schedule or on demand.
- **Debugging**: breakpoints, stepping and variable inspection, with recordings in place of a phone.
- **`gs` command-line tool**: profile scaffolding, type checking and replay tests; `gs device` also works a phone without mirroring (list, screenshot, install, push and pull, shell, logcat, battery, recording, a windowless session), all with `--json`.

### Extensions

- Extension packages (`.gsext`) can provide themes, picture filters, profiles, logic, native plug-ins, device support, interface languages and AI model services.
- Permissions are granted per extension; packages can be signed and publishers verified; restricted native extensions run in a separate process.
- Bundles (`.gsbundle`) install several extensions at once; update checks and troubleshooting are built in.
- GameScrcpy ships without extensions. See the [extension guide](docs/extensions/README.en.md) to write one.

### AI assistance

- **AI assistant**: helps write blueprints, explains blocks and troubleshoots connections, aware of what is being edited. It uses your own OpenAI- or Anthropic-compatible endpoint; the key is stored in the Windows Credential Manager.
- **Local MCP server**: lets tools such as Claude and Cursor read and write profiles and blueprints, run tests and inspect recordings.

### Other

- **Companion app** (optional, installed on the phone): shows the cursor and key hints on the phone and accepts typing from the PC keyboard.
- Dark and light themes, a command palette (Ctrl+K) and customizable shortcuts.
- Illustrated built-in help (F1) and guided tours; the interface is available in Simplified Chinese and English, and language packs can add more.

### Experimental

- **AOA touch**: the phone sees the PC as a USB touch screen, so USB debugging is not required.
- **Touch boxes**: hardware provided by an extension acts as the phone's touch screen and keyboard. The ESP32 touch box is published separately in [GameScrcpy-ESP32](https://github.com/NuoRan/GameScrcpy-ESP32).
- **Capture cards**: an HDMI capture card as the picture source.
- **Gamepad pass-through**: the gamepad is handed directly to the game.

## Screenshots

| Devices | Mirror window |
|:---:|:---:|
| <img src="docs/images/devices.png" alt="Devices page" width="420"> | <img src="docs/images/mirror.png" alt="Mirror window" width="420"> |
| **Key mapping editor** | **Blueprint editor** |
| <img src="docs/images/keymap-editor.png" alt="Key mapping editor" width="420"> | <img src="docs/images/blueprint.png" alt="Blueprint editor" width="420"> |

## Requirements

| Item | Requirement |
|:--|:--|
| Operating system | Windows 10 or Windows 11, 64-bit |
| Graphics | Direct3D 11 recommended; without a usable graphics card the processor decodes and draws, with lower performance |
| Phone | Android 9 or later; audio and wireless pairing require Android 11 or later |
| Connection | A USB cable, or the same local network as the PC |

## Installation

Download one of the following from [Releases](https://github.com/NuoRan/GameScrcpy/releases/latest):

| Package | File | Notes |
|:--|:--|:--|
| Installer | `GameScrcpy-<version>-setup.exe` | Installs for the current user without administrator rights. Data is kept in `%APPDATA%\GameScrcpy` and survives uninstallation. |
| Portable | `GameScrcpy-<version>-portable.zip` | Unzip and run `GameScrcpy.exe`. Data is kept in the `data` folder next to it. |

Both packages include adb and the runtime libraries; neither the Android SDK nor the Visual C++ runtime needs to be installed.

> [!NOTE]
> The program is not code-signed yet. If Windows shows "Windows protected your PC" on first launch, choose "More info", then "Run anyway".

## Getting started

1. On the phone, turn on Developer options and USB debugging. The guide shown at first launch gives the steps for each phone brand.
2. Connect the phone with a USB cable and allow USB debugging on the phone.
3. On the Devices page, select the phone and choose Mirror.
4. In the mirror window's toolbar, open Edit key mapping, drag components onto the game's buttons and assign keys.
5. Press F1 for the complete user guide.

## Documentation

| Document | Contents |
|:--|:--|
| [User guide](docs/README.md) | Connecting, mirroring, key mapping, profiles, scripts, extensions and troubleshooting; the same pages as F1 in the app |
| [Script API reference](sdk/docs/README.md) | Every interface available to blueprints and TypeScript |
| [Extension guide](docs/extensions/README.en.md) | Manifest, logic and native interfaces, testing, signing and publishing |
| [Architecture](docs/architecture.md) | The modules and how they fit together |
| [Protocol](protocol/SPEC.md) | The protocol between the PC and the phone |
| [Changelog](CHANGELOG.md) | Changes in each release |

## Building from source

Building requires Windows 10/11 x64, Visual Studio 2022 (MSVC), Qt 6.12 (msvc2022_64), CMake 3.28 or later and Python 3.10 or later; the phone side also needs JDK 17 and the Android SDK. All third-party dependencies are in the repository, and the build does not download anything.

```powershell
$env:GS_QT_DIR = 'C:\Qt\6.12.1\msvc2022_64'
. .\tools\dev-env.ps1
cmake --workflow --preset msvc-debug
```

The output is in `build/msvc-debug/bin`. Build presets, the Android build, tests and coding conventions are described in the [contributing guide](CONTRIBUTING.en.md).

## Contributing

Issues and pull requests are welcome. Please read the [contributing guide](CONTRIBUTING.en.md) and the [code of conduct](CODE_OF_CONDUCT.md) first, and open an issue to discuss larger changes before starting.

## Support

- **Bug reports**: [GitHub Issues](https://github.com/NuoRan/GameScrcpy/issues). Attach the file created by Settings > About > Diagnostics > Export….
- **Security issues**: report them privately as described in [SECURITY.md](SECURITY.md), not in public.
- **Community**: QQ group 762961615
- **Sponsoring**: GameScrcpy is free and open source; development can be supported on [Afdian](https://afdian.com/a/GameScrcpy).

## License

GameScrcpy is released under the [Apache License 2.0](LICENSE).

## Acknowledgements

- [scrcpy](https://github.com/Genymobile/scrcpy): the reference design for GameScrcpy.
- [QtScrcpy](https://github.com/barry-ran/QtScrcpy): the basis of GameScrcpy 1.x.
- Third-party components, their versions and licenses are listed in [third_party/README.md](third_party/README.md) and in the app under Settings > About > Open-source licenses.
