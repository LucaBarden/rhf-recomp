<p align="center">
  <img src="docs/images/banner.png" alt="Rhythm Heaven Fever Recomp" width="100%">
</p>

<p align="center">
  <b>Rhythm Heaven Fever, running natively on Windows and Linux. No emulator. Built on your PC, from your own disc.</b>
</p>

<p align="center">
  <a href="https://github.com/LucaBarden/rhf-recomp/actions/workflows/ci.yml"><img src="https://github.com/LucaBarden/rhf-recomp/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://github.com/LucaBarden/rhf-recomp/releases/latest"><img src="https://img.shields.io/github/v/release/LucaBarden/rhf-recomp?include_prereleases&label=release&color=ff4fa0" alt="Latest release"></a>
  <a href="https://github.com/LucaBarden/rhf-recomp/releases"><img src="https://img.shields.io/github/downloads/LucaBarden/rhf-recomp/total?color=ffd23f" alt="Downloads"></a>
  <img src="https://img.shields.io/badge/platforms-Windows%20%7C%20Linux-3ed6ff" alt="Platforms: Windows and Linux">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-6bf2b4" alt="License: GPL-3.0-or-later"></a>
</p>

<p align="center">
  <a href="#quick-start">Quick start</a> ·
  <a href="#screenshots">Screenshots</a> ·
  <a href="#requirements">Requirements</a> ·
  <a href="#build-from-source">Build from source</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#faq">FAQ</a> ·
  <a href="#credits">Credits</a>
</p>

---

> [!IMPORTANT]
> This repository and its releases contain **no game code, no game assets and no disc images**. You need your own
> legally obtained copy of **Rhythm Heaven Fever for Wii, USA version (`SOME01`)**. The launcher translates the
> game on your PC from your own disc; nothing from the game is ever downloaded or uploaded.

Rhythm Heaven Fever Recomp is a **static recompilation** of Rhythm Heaven Fever. The game's PowerPC machine code is
translated to C++ and compiled into a native program; the Wii hardware it talks to (graphics, audio DSP, Wii
Remote, disc, NAND, IOS) is reimplemented underneath. The result runs like any PC game: 60 fps, native 16:9,
higher internal resolutions, keyboard and gamepad input.

The project is a fork of [Wii Party Recomp](https://github.com/arelkair/wiiparty-recomp), whose engine and
recompiler do the heavy lifting, ported to Rhythm Heaven Fever with a launcher of its own.

## Screenshots

<table>
  <tr>
    <td><img src="docs/images/launcher-home.png" alt="Launcher home screen"></td>
    <td><img src="docs/images/launcher-files.png" alt="Picking the disc image"></td>
  </tr>
  <tr>
    <td align="center"><sub>Home</sub></td>
    <td align="center"><sub>Your game: dumps on your PC are found and checked</sub></td>
  </tr>
  <tr>
    <td><img src="docs/images/launcher-convert.png" alt="Converting the game"></td>
    <td><img src="docs/images/launcher-play.png" alt="Ready to play"></td>
  </tr>
  <tr>
    <td align="center"><sub>Converting, with a rhythm-track progress bar</sub></td>
    <td align="center"><sub>Ready to groove</sub></td>
  </tr>
</table>

## Features

- **Native on Windows and Linux**: the whole game runs as translated C++, no emulator or JIT.
- **One-file launcher** that does everything: finds your dump, checks it, downloads the build tools (checked
  against their official SHA-256), translates and compiles the game, and starts it.
- **Native 16:9**: the game's own widescreen mode, so you see more of the stage instead of a stretched image.
- **Locked 60 fps** and up to 6× the console's internal resolution.
- **Keyboard, mouse and gamepads** (through SDL3), fully rebindable; real Wii Remotes paired with the PC are
  experimental.
- **Accurate audio**: the game's own DSP microcode is recompiled and runs in lockstep with the CPU.
- **Save backups**: your save is copied before every start.
- **English and German** launcher, everything drawn in code, with original artwork only.

## Quick start

1. **Download** the launcher for your system from the [latest release](https://github.com/LucaBarden/rhf-recomp/releases/latest):
   - Windows 10/11 (64-bit): `rhf-recomp-launcher-windows-x64.exe`
   - Linux x86_64: `rhf-recomp-launcher-linux-x86_64.AppImage` (run `chmod +x` on it first)
2. **Dump your disc.** Use your own Wii (for example [CleanRip](https://wiibrew.org/wiki/CleanRip)) to create an
   `.iso`, `.rvz`, `.wbfs`, `.ciso`, `.wia` or `.gcm` of the USA disc.
3. **Start the launcher and press *Let's go!*** It looks for disc images in Downloads, Desktop, Documents, Videos
   and the top of your drives and reads each one's game ID. Pick yours, browse for it, or drop the file on the window.

   <img src="docs/images/launcher-files.png" alt="Your game files" width="640">

4. **Choose the install folder** (default `%LOCALAPPDATA%\RhythmHeavenFeverRecomp`), the desktop shortcut and
   the language, then press **Convert!**

   <img src="docs/images/launcher-setup.png" alt="Setup" width="640">

5. **Wait for the conversion.** The first one takes about 10 to 20 minutes, depending on your CPU; you can open
   the details to see every command and its output.

   <img src="docs/images/launcher-convert.png" alt="Converting" width="640">

6. **Fever time!** Press **PLAY**. From now on the launcher opens straight on the Play screen; *Convert again*
   rebuilds the game after an update.

   <img src="docs/images/launcher-done.png" alt="Done" width="640">

> [!NOTE]
> The launcher is not code-signed yet, so Windows SmartScreen may show "Windows protected your PC" on first start:
> choose **More info**, then **Run anyway**. Every release lists SHA-256 checksums and carries a build provenance
> attestation (`gh attestation verify <file> --repo LucaBarden/rhf-recomp`). See [docs/SIGNING.md](docs/SIGNING.md).

## Requirements

| | Windows | Linux |
| :--- | :--- | :--- |
| System | Windows 10 or 11, 64-bit | x86_64, glibc 2.38+ (Ubuntu 24.04, Debian 13, Fedora 39 or newer) |
| Graphics | Direct3D 11 | OpenGL 4.1 |
| Memory | 4 GB (8 GB or more for a faster build) | same |
| Disk | about 5 GB free for the build | same |
| Build tools | downloaded by the launcher (about 70 MB) | install with your package manager, see [Build from source](#linux) |
| Disc | **Rhythm Heaven Fever, USA (`SOME01`)** | same |

The European *Rhythm Paradise* (`SOMP01`), the Japanese and the Korean versions are not supported yet; the launcher
recognises them and says so.

## Controls

Every key can be changed in the in-game options (F10) or in `games/rhf/settings.ini`. Gamepads work as Wii Remotes.

| Wii Remote | Keyboard and mouse |
| :--- | :--- |
| A | Left click, Enter or Space |
| B | Right click or Backspace |
| D-pad | Arrow keys or W A S D |
| + / − / HOME | Plus / Minus / H |
| 1 / 2 | 1 / 2 |

| Key | Action |
| :--- | :--- |
| F9 | Screenshot (saved to `screenshots/`) |
| F10 | Options menu (resolution, full screen, key bindings) |
| F11 | Full screen |

## Where your files are

Everything lives in the install folder:

| Path | What |
| :--- | :--- |
| `games/rhf/nand/title/00010000/534f4d45/data/Riq.dat` | your save |
| `games/rhf/backups/` | automatic save backups, one per start |
| `games/rhf/settings.ini` | options and key bindings |
| `logs/game.log` | the game's log, attach it to bug reports |
| `bin/rhf.exe` | the native game |

## Launcher command line

| Option | What it does |
| :--- | :--- |
| `--install <disc>` | Converts the disc without a window and exits (code 0 on success); writes `build/install.log` |
| `--language en\|de` | Interface language for this run |
| `--screenshot <prefix>` | Renders every page with sample data to PNG files |
| `--banner <file>` | Renders the banner at the top of this README |
| `--benchmark <file>` | Measures the frame time of every page |

Put an empty `portable.txt` next to the launcher to keep everything (install, settings) in a `game` folder beside it.

## Build from source

The launcher builds the game exactly like this; doing it by hand is useful for development.

### Windows

Requirements: [Python 3.11+](https://www.python.org/downloads/), [CMake 3.24+](https://cmake.org/download/) and
[Git](https://git-scm.com/). The compiler, Ninja and nodtool come from one script.

```powershell
git clone https://github.com/LucaBarden/rhf-recomp.git
cd rhf-recomp
python tools/fetch_toolchain.py          # MinGW-w64 GCC 15.2, Ninja 1.13.2, nodtool 1.4.4 into toolchain/
. .\tools\rhf_env.ps1                    # puts them on PATH for this PowerShell session
```

Put your disc image at `games/rhf/disc/rhf.rvz` (or `.iso`; adjust `disc` in `games/rhf/game.toml`), then:

```powershell
nodtool extract games/rhf/disc/rhf.rvz games/rhf/extracted
python tools/fetch_sdl.py                # SDL3 for gamepads
python recompiler/recomp.py              # PowerPC -> C++ (build/rhf/generated/dol)
python recompiler/dsp/recomp_dsp.py      # AX DSP microcode -> C++
cmake -S . -B build/out -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/out --target rhf
.\build\out\rhf.exe                      # run from the repository root
```

### Linux

```sh
# Debian and Ubuntu
sudo apt install g++ cmake ninja-build python3 curl libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev \
  libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev libegl-dev libgl-dev \
  libpulse-dev libasound2-dev libudev-dev libdbus-1-dev
# Fedora: sudo dnf install gcc-c++ cmake ninja-build python3 libX11-devel libXext-devel libXrandr-devel libXcursor-devel \
#   libXi-devel libXScrnSaver-devel libXtst-devel libxkbcommon-devel wayland-devel wayland-protocols-devel libdecor-devel \
#   mesa-libEGL-devel mesa-libGL-devel pulseaudio-libs-devel alsa-lib-devel systemd-devel dbus-devel
# Arch: sudo pacman -S --needed gcc cmake ninja python sdl3
```

Get [nodtool](https://github.com/encounter/nod/releases) for Linux, then run the same steps as on Windows without
`fetch_toolchain.py`, `rhf_env.ps1` and `fetch_sdl.py` (CMake builds SDL3 itself), and start `./build/out/rhf`.

### The launcher

```powershell
cmake -S launcher -B build/launcher -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/launcher             # build/launcher/rhf-recomp-launcher.exe
```

On Linux, `python3 tools/make_appimage.py` builds the AppImage. The launcher embeds the source it builds from:
every file git knows about under `engine/`, `recompiler/`, `games/rhf/`, `third_party/` and `tests/`, never ignored
files such as discs, extracted data or saves.

### Tests

These need no game data; CI runs them on every pull request and before every release. The translator tests check
the generated C++ against a reference model that needs numpy (`python -m pip install numpy`):

```powershell
cmake -S . -B build/ci -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/ci --target runtime_tests translator_tests
ctest --test-dir build/ci --output-on-failure
```

### Making a release

Builds only happen for version tags. Tag the commit you want to ship and push the tag:

```powershell
git tag v0.1.0
git push origin v0.1.0
```

The [release workflow](.github/workflows/release.yml) then tests exactly that commit, builds the Windows launcher and
the Linux AppImage from it, and publishes them as a GitHub release with `SHA256SUMS.txt` and build attestations
(a tag with a suffix such as `v0.2.0-beta.1` becomes a pre-release). Plain commits to `main` build nothing.

### Analysis tables

`games/rhf/analysis/` lists every function of the USA executable (8,103, 5,588 of them named). It was generated from
the [Rhythm Heaven Fever decompilation](https://github.com/conhlee/rhf) (CC0) and only holds addresses, sizes and
names. To regenerate it:

```powershell
git clone https://github.com/conhlee/rhf.git ref/rhf-decomp
python tools/rhf_import_analysis.py      # with the disc extracted it also checks main.dol and finds the DSP microcode
```

## How it works

```mermaid
flowchart LR
    disc[("Your disc image<br/>SOME01")] -->|nodtool extract| dol["main.dol<br/>PowerPC code"]
    disc -->|nodtool extract| files["Game files<br/>(read at run time)"]
    tables["games/rhf/analysis<br/>function list from the decomp"] --> recomp
    dol --> recomp["recompiler/recomp.py<br/>PowerPC → C++"]
    dol --> dsp["recompiler/dsp/recomp_dsp.py<br/>AX microcode → C++"]
    recomp --> gcc["GCC"]
    dsp --> gcc
    engine["engine/<br/>OS · IOS · GX → D3D11/OpenGL<br/>DSP · Wii Remote · NAND"] --> gcc
    gcc --> exe(["rhf.exe<br/>native game"])
    files --> exe
```

- **Recompiler**: every one of the 8,140 functions in `main.dol` becomes C++ that works on an emulated register
  file and the Wii's memory map. Indirect jumps go through a function table; the few OS routines that switch
  stacks or contexts are replaced by runtime handlers.
- **Engine**: the hardware the game expects, rebuilt for the PC: the Hollywood GPU's GX pipeline and TEV combiners on
  Direct3D 11 or OpenGL, the DSP running the game's own recompiled AX microcode, IOS (disc, NAND, file system),
  the Bluetooth stack with emulated Wii Remotes, and the OS's threads and interrupts.
- **Game**: `games/rhf` holds only configuration: the accepted `main.dol` hash, the analysis tables and a short
  description of the game for the engine.

## Project layout

```
├── engine/              Wii runtime: CPU state, OS, IOS, GX renderer, DSP audio, input, platform layer
├── recompiler/          PowerPC and DSP static recompilers (Python)
├── games/rhf/           Rhythm Heaven Fever: game.toml, analysis tables, icon
├── launcher/
│   ├── rhf/             the launcher's interface: screens, animations, disc detection
│   └── src/             install backend: payload, toolchain, build runner, preferences
├── tests/               engine runtime tests, translator tests, recompiler unit tests
├── tools/               toolchain, analysis import, AppImage and README image scripts
├── third_party/         Dolphin's DSP core and free DSP ROMs, stb, Monocypher
└── docs/                signing guide and images
```

## Status

**Alpha.** The game boots, all menus and the rhythm games run at 60 fps in native 16:9 with sound. Things may still
break in individual rhythm games; please report them.

- [x] Recompile `main.dol` (8,140 functions) and the AX DSP microcode
- [x] Boot, menus, save files
- [x] Rhythm games playable
- [x] Launcher for Windows and Linux with automatic builds and releases
- [ ] Audio latency calibration for perfect timing
- [ ] Every rhythm game checked against the console
- [ ] European (`SOMP01`) and Japanese versions
- [ ] Code-signed Windows releases

## FAQ

**Is this legal?** The repository contains only original code, configuration and function names from a public
domain (CC0) decompilation. You build the game from your own disc on your own PC; nothing from the game is
distributed. Do not share the built game, the extracted files or your disc image.

**Why does the launcher need to compile anything?** Distributing a built game would mean distributing Nintendo's
code. Building on your PC keeps the project clean and also makes the game run as well as possible on your
processor.

**My disc is the European *Rhythm Paradise*.** Not supported yet. The executable differs from the USA one; porting
the analysis tables to it is on the roadmap.

**macOS?** Not yet. The engine renders with Direct3D 11 or OpenGL 4.1 and has not been ported to macOS.

**Where do I report problems?** [Open an issue](https://github.com/LucaBarden/rhf-recomp/issues/new/choose) and attach
`logs/game.log` from the install folder.

## Contributing

Pull requests are welcome; read [CONTRIBUTING.md](CONTRIBUTING.md) first, especially the rules about game data.
Security problems go through [SECURITY.md](SECURITY.md).

## Credits

- [Wii Party Recomp](https://github.com/arelkair/wiiparty-recomp) by Arel Kair and contributors: the engine,
  recompiler and launcher backend this project is built on.
- [conhlee/rhf](https://github.com/conhlee/rhf): the Rhythm Heaven Fever decompilation (CC0) the function list comes from.
- [Dolphin](https://dolphin-emu.org/): reference for several hardware components and the free DSP ROMs.
- [nod](https://github.com/encounter/nod) (nodtool), [SDL](https://libsdl.org/), [Dear ImGui](https://github.com/ocornut/imgui),
  [Inter](https://rsms.me/inter/), [stb](https://github.com/nothings/stb), [Monocypher](https://monocypher.org/).

Full provenance and licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## License

Rhythm Heaven Fever Recomp is free software under the [GNU General Public License, version 3 or later](LICENSE).

*Rhythm Heaven Fever is a trademark of Nintendo. This is an unofficial fan project, not affiliated with or endorsed by
Nintendo.*
