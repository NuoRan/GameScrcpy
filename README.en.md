<div align="center">

<img src="docs/images/logo.png" width="88" height="88" alt="GameScrcpy">

# GameScrcpy

**Play Android games on Windows with a keyboard, a mouse and a gamepad**

Low-latency mirroring · keys placed right on the picture · logic in blueprints or TypeScript · vision and automated tasks

[![Release](https://img.shields.io/github/v/release/NuoRan/GameScrcpy?style=flat-square&color=FF6B3D)](https://github.com/NuoRan/GameScrcpy/releases/latest) [![Downloads](https://img.shields.io/github/downloads/NuoRan/GameScrcpy/total?style=flat-square&color=4C8DFF)](https://github.com/NuoRan/GameScrcpy/releases) [![CI](https://img.shields.io/github/actions/workflow/status/NuoRan/GameScrcpy/ci.yml?branch=main&style=flat-square&label=CI)](https://github.com/NuoRan/GameScrcpy/actions/workflows/ci.yml) [![License](https://img.shields.io/badge/license-Apache%202.0-2DD4BF?style=flat-square)](LICENSE) [![Platform](https://img.shields.io/badge/Windows%2010%20%2F%2011-x64-0078D4?style=flat-square)](#download-and-requirements)

[**Download**](https://github.com/NuoRan/GameScrcpy/releases/latest) · [Help](docs/README.md) · [Changelog](CHANGELOG.md) · [简体中文](README.md)

</div>

<br>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/hero-dark.webp">
  <img src="docs/images/hero-light.webp" alt="The Devices page and a mirror window of GameScrcpy">
</picture>

<br>

GameScrcpy mirrors an Android phone to a Windows computer with low latency and turns keyboard, mouse and gamepad input into touches on the phone. You place keys right on the mirrored picture, bind them and try them on the spot; anything that needs a decision or repeats is written as logic in blueprints or TypeScript, with vision and tasks to run it for you. Free and open source.

## Why GameScrcpy

<table>
<tr>
<td width="50%" valign="top">

**Fast and sharp**<br>
Hardware decoding of H.264, H.265 and AV1 with the phone's sound in sync; measure the end-to-end latency from the mirror window at any time.

</td>
<td width="50%" valign="top">

**Keys on the picture**<br>
Drag a component onto a game button, press a key to bind it and play. One profile per game, chosen automatically when the game opens.

</td>
</tr>
<tr>
<td width="50%" valign="top">

**Keys that think**<br>
Rapid fire, recoil control, combos, find-and-tap: wire blocks in a blueprint or write TypeScript, call one from the other, and debug with breakpoints.

</td>
<td width="50%" valign="top">

**Open and extensible**<br>
Extension packs add themes, filters, blocks and device support; the AI assistant helps write logic, and a local MCP server lets Claude or Cursor read and write profiles.

</td>
</tr>
</table>

## Features

### Mirroring

<img src="docs/images/mirror.webp" alt="A mirror window">

- Connect over USB, wireless debugging (QR code or pairing code) or network debugging; video can go over direct Wi-Fi, and the connection can be switched while mirroring.
- Phones on the same Wi-Fi with wireless debugging on appear under Phones nearby, ready to pair in one click.
- The toolbar is made of widgets you pick and arrange: screenshot, record, volume, rotate, screen off, camera lock, latency test and about thirty more.
- Mirror several phones at once, watch them in a grid, and let one lead the others in sync.
- Record the picture, sound and input, export to MP4, or replay a recording to test your logic.

### Editing a profile: picture · logic · vision

<img src="docs/images/editor.webp" alt="The picture view of the profile editor">

- One editor, three modes: place keys on the picture, write blueprints and code in Logic, mark templates and colors in Vision.
- Built-in tap, hold, rapid fire, swipe, WASD stick, camera, skill, direction wheel and action wheel components, bound right where you drop them.
- Key conflicts are shown at a glance and fixed in one click; with no phone mirroring, the game's last picture is used.
- Xbox, PlayStation and Switch Pro controllers can be mapped to keys or handed straight to the game.

### Logic and vision

<img src="docs/images/logic.webp" alt="The logic view with blueprints and code">

- **Blueprints**: one file per key, blocks and wires; a block inserted on a wire connects itself to both sides.
- **TypeScript**: calls blueprints and is called by them; a code function shows which blueprints use it.
- **Debugging**: breakpoints, stepping, variables and watches, a live state machine; record a run in the editor and test on the recording.
- **Vision**: find images and colors and read text on the picture; a test that finds nothing says how close the nearest place came.

<img src="docs/images/vision.webp" alt="The vision mode">

### Devices and many phones

<img src="docs/images/devices.webp" alt="The Devices page">

- The phone being mirrored takes the lead: live picture, latency, frame rate and bitrate trends and its current profile.
- Connecting shows each step; an error comes with the fix, such as "Reconnect at 1080p".
- Each phone can have its own quality, sound and input settings while the rest follow the global ones.
- Apps and files work without mirroring: install apps, push and pull files, run apps on an independent display.

### Tasks and automation

<img src="docs/images/task-runs.webp" alt="The run records of a task">

- Tasks run logic on a schedule or on demand, on the phones you choose and with the profile you choose for the run.
- Every step of every run is kept with the picture at that moment; click a step to open it in the logic.
- The `gs` command line creates profiles, type-checks and runs replay tests, and works a phone without mirroring, all with `--json` output.

### AI assistant and MCP

<img src="docs/images/assistant.webp" alt="The AI assistant window">

- Helps with the profile and blueprint you are editing: writes logic, explains blocks and tracks down connection problems. Reading runs by itself, changes ask first and can be undone.
- Switch the model, deep thinking and context length inside a conversation; use your own OpenAI- or Anthropic-compatible service, with the key kept in Windows Credential Manager.
- A local MCP server lets Claude Desktop, Cursor and other tools read and write profiles, run tests and view recordings; drafts from an outside AI are previewed before you adopt them.

### Appearance

<img src="docs/images/themes.webp" alt="Dark and light themes in blue and neutral styles">

- Dark and light themes, blue and neutral styles; the light behind the windows moves slowly and is different every time the program opens.
- Reduced transparency and reduced motion follow Windows or can be set on their own.
- Global search in the title bar (Ctrl K) covers commands, settings, profiles, phones and help; deleting and restoring defaults can be undone.

### More

- **Extensions**: extension packs (`.gsext`) can provide themes, picture filters, profiles, logic blocks, native plugins, device support, interface languages and AI model services, with per-permission consent and signature checks. See the [extension guide](docs/extensions/README.md).
- **Companion app** (optional, on the phone): shows a pointer and a key hint bar on the phone, with quick switches kept in sync with the computer.
- **Experimental**: AOA touch (no USB debugging needed), an HDMI capture card as the picture source, and the ESP32 touch box (see [GameScrcpy-ESP32](https://github.com/NuoRan/GameScrcpy-ESP32)).
- **Help**: built-in illustrated help (F1 opens the article for the current page) and tours by chapter; the interface comes in Simplified Chinese and English.

## Getting started

1. Turn on Developer options and USB debugging on the phone. On the first start, the guide shows the exact steps for your phone's brand.
2. Connect the phone with a cable, allow USB debugging on the phone, then choose Mirror on the Devices page.
3. In the mirror window's toolbar choose Edit keys, drag components onto the game's buttons, press the keys you want and save.

See the [help](docs/README.md) for more, or press F1 in the program.

## Download and requirements

Download from [Releases](https://github.com/NuoRan/GameScrcpy/releases/latest):

| File | What it is |
|:--|:--|
| `GameScrcpy-<version>-setup.exe` | **The installer (recommended).** Installs for the current user without administrator rights; installing over an older version upgrades it. |
| `GameScrcpy-<version>-portable.zip` | **The portable build.** Unzip and run `GameScrcpy.exe`; data stays in the `data` folder next to it. |

Both include adb and the runtime; there is no Android SDK or Visual C++ runtime to install.

| | Requirement |
|:--|:--|
| System | Windows 10 or Windows 11, 64-bit |
| Graphics | Direct3D 11 recommended; without a usable GPU the processor decodes and draws, more slowly |
| Phone | Android 9 or later; audio and wireless pairing need Android 11 or later |
| Connection | A USB cable, or the same local network as the computer |

> [!NOTE]
> The program is not code-signed yet. If Windows says "Windows protected your PC" on the first run, choose "More info", then "Run anyway".

## Documentation

| Document | Contents |
|:--|:--|
| [Help](docs/README.md) | Connecting, mirroring, keys, profiles, logic, extensions and FAQ; the same as F1 in the program |
| [Script API reference](sdk/docs/README.md) | Everything blueprints and TypeScript can use |
| [Extension guide](docs/extensions/README.md) | Manifests, logic and native interfaces, testing, signing and publishing |
| [Architecture](docs/architecture.md) | What each module does and how they fit together |
| [Protocol](protocol/SPEC.md) | The protocol between the computer and the phone |
| [Changelog](CHANGELOG.md) | What changed in each version |

## Building from source

You need Windows 10/11 x64, Visual Studio 2022 (MSVC), Qt 6.12 (msvc2022_64), CMake 3.28 or later and Python 3.10 or later; the phone side also needs JDK 17 and the Android SDK. All third-party dependencies are in the repository, and building never goes online.

```powershell
$env:GS_QT_DIR = 'C:\Qt\6.12.1\msvc2022_64'
. .\tools\dev-env.ps1
cmake --workflow --preset msvc-debug
```

The output is in `build/msvc-debug/bin`. Presets, the phone-side build, tests and code conventions are in the [contributor guide](CONTRIBUTING.en.md).

## Getting involved

- **Issues**: [GitHub Issues](https://github.com/NuoRan/GameScrcpy/issues). Please attach the file from Settings › About › Export diagnostics.
- **Contributing**: read the [contributor guide](CONTRIBUTING.en.md) and the [code of conduct](CODE_OF_CONDUCT.md) first; open an issue to discuss larger changes.
- **Security**: report privately as described in [SECURITY.md](SECURITY.md), not in public.
- **Community**: QQ group 762961615
- **Sponsoring**: GameScrcpy is free and open source; you can support it on [Afdian](https://afdian.com/a/GameScrcpy).

## License and thanks

GameScrcpy is released under the [Apache License 2.0](LICENSE).

- [scrcpy](https://github.com/Genymobile/scrcpy): the design reference for GameScrcpy.
- [QtScrcpy](https://github.com/barry-ran/QtScrcpy): GameScrcpy 1.x was built on it.
- Third-party components with their versions and licenses are listed in [third_party/README.md](third_party/README.md), and in the program under Settings › About › Open source licenses.
