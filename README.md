# simpleQR

A tiny, zero-bloat Windows utility for scanning QR codes anywhere on your screen with a global hotkey.

[![CI](https://github.com/BismuthRaven/simpleQR/actions/workflows/ci.yml/badge.svg)](https://github.com/BismuthRaven/simpleQR/actions/workflows/ci.yml)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

## Overview

Press **`Win + Shift + Q`**, drag a box around any QR code on screen, and immediately copy the decoded text or follow the link—then `simpleQR` gets out of your way.

Built with pure Win32 C++20 and a statically linked [quirc](https://github.com/dlbeer/quirc) decoder:
- **Single standalone executable** (~150 KB, statically linked MSVC runtime, no installer frameworks or `.NET`/WebView dependencies).
- **Near-zero idle footprint** — sleeps in `GetMessageW` on a message-only window (`0%` idle CPU, minimal working set).
- **Multi-monitor & Per-Monitor DPI v2 aware** — crisp UI across mixed-DPI displays.
- **Dark-mode QR support** — automatically falls back to luminance-inverted decoding for light-on-dark QR codes.
- **Safe link handling** — only offers **Open Link** for validated `http://` and `https://` URLs; arbitrary schemes (`javascript:`, `file://`, `ms-msdt:`, UNC paths, etc.) are treated strictly as plain text.

## Installation

### From Releases (Recommended)

1. Download the latest binaries from the [Releases](https://github.com/BismuthRaven/simpleQR/releases) page.
2. Run **`simpleQR-install.exe`** (or run `simpleQR.exe --install`).

What installation does—and *only* what it does:
- Copies `simpleQR.exe` to `%LOCALAPPDATA%\simpleQR\simpleQR.exe`
- Adds a per-user startup entry under `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` (`simpleQR`)
- Launches the background hotkey listener immediately (no administrator privileges or Windows service required)

Re-running the installer cleanly stops any running instance and overwrites the executable in place.

### Portable / No-Install Mode

Run `simpleQR.exe` directly from any folder. It will listen for `Win + Shift + Q` in the background without copying files or modifying the registry. Run `simpleQR.exe --quit` to stop it.

### Uninstalling

Run **`simpleQR-uninstall.exe`** (or `simpleQR.exe --uninstall`).
This stops the running process, removes the `HKCU` startup registry value, and deletes `%LOCALAPPDATA%\simpleQR`. Zero leftover files or metadata.

## Usage

1. Press **`Win + Shift + Q`** from anywhere in Windows.
2. **Click and drag** across the QR code on your screen (`Esc` or right-click cancels).
3. In the popup anchored below your selection:
   - Click **Open Link** (or press `Enter`) if the QR code contains an `http`/`https` URL.
   - Click **Copy** to copy the decoded UTF-8 text to the clipboard.
   - Press `Esc` or click outside the popup to dismiss it automatically.

### Command-Line Flags

| Command | Behavior |
|---|---|
| `simpleQR.exe` | Starts the background `Win + Shift + Q` listener (single-instance). |
| `simpleQR.exe --install` | Stops any running instance, installs to `%LOCALAPPDATA%\simpleQR`, registers startup at login, and starts listening. |
| `simpleQR.exe --uninstall` | Stops any running instance, removes the startup registry entry, and deletes the installed binary. |
| `simpleQR.exe --quit` | Signals the running `simpleQR` background instance to exit cleanly. |

> **Tip:** Naming a copy of the binary with `install`/`setup` or `uninstall` in its filename (such as `simpleQR-install.exe` and `simpleQR-uninstall.exe`) triggers install or uninstall mode automatically when double-clicked.

## Building from Source

### Prerequisites

- **Windows 10 / 11**
- **CMake 3.20+**
- **Visual Studio 2022+** (or Build Tools for Visual Studio) with the *Desktop development with C++* workload (`MSVC`, `clang-cl`, or `clang` targeting the MSVC ABI)

### Build Steps

```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

After building, release artifacts (`simpleQR.exe`, `simpleQR-install.exe`, and `simpleQR-uninstall.exe`) are copied to the `release/` folder.

## Contributing

Issues, bug reports, feature discussions, and pull requests are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) before submitting changes.

## License

`simpleQR` is free and open-source software licensed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`) — see [LICENSE](LICENSE) for full details.

QR recognition uses [quirc](https://github.com/dlbeer/quirc) by Daniel Beer (`third_party/quirc`), distributed under the permissive [ISC License](third_party/quirc/LICENSE).

