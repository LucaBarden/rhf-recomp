# Rhythm Heaven Fever launcher

A single `rhf-recomp-launcher.exe` that turns a player's own Rhythm Heaven Fever disc (USA, `SOME01`) into a
native Windows game. It contains everything except the game: the engine, the recompiler, the analysis tables and
the build scripts are packed inside it; the build tools are downloaded on first use and checked against their
published SHA-256.

## What the player sees

1. **Home**: "Turn your disc into a PC game" and one button.
2. **Your game**: the launcher searches Downloads, Desktop, Documents, Videos (two folders deep) and the top of
   every drive for `.iso .rvz .wbfs .ciso .wia .gcm`, reads the game ID from the file header and marks the USA disc
   as supported (PAL and other games get an explanation). Browse... or drag & drop also work.
3. **Setup**: install folder, desktop shortcut, language (English or German).
4. **Convert**: verifies and extracts the disc, checks `main.dol` against the hash in `games/rhf/game.toml`,
   recompiles the PowerPC and DSP code and compiles it, with a rhythm-track progress bar and a log.
5. **Fever time!** and then **PLAY**; the home screen afterwards has Play, Saves, Folder and Convert again.

Default install folder: `%LOCALAPPDATA%\RhythmHeavenFeverRecomp`. With a `portable.txt` next to the launcher,
everything goes into a `game` folder beside it instead.

## Building it

```powershell
. .\tools\rhf_env.ps1
```

```powershell
cmake -S launcher -B build/launcher -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```powershell
cmake --build build/launcher
```

The result is `build/launcher/rhf-recomp-launcher.exe`. On Linux, `python3 tools/make_appimage.py` packs it as an AppImage; the release workflow builds both for every version tag and attaches them to the release (`.github/workflows/release.yml`). The payload is taken from the files git knows about
(committed or new, never ignored ones), so discs, extracted files, saves and builds can never end up inside.

Optional, next to the launcher for offline installs:

- `tools/` with `nodtool/`, `ninja/` and `mingw/MinGW/bin` (the layout of the project's `toolchain/` folder):
  used instead of downloading.
- `tools/sdl3/SDL3-devel-3.4.16-mingw.tar.gz`: used instead of downloading SDL.

## Command line

| Option | What it does |
| :--- | :--- |
| `--install <disc>` | Converts the disc without a window; writes `build/install.log` in the install folder; exit code 0 on success |
| `--screenshot <prefix>` | Renders every page with sample data to `<prefix>0.png` ... `<prefix>8.png` (window stays hidden) |
| `--language en\|de` | Interface language for this run |
| `--banner <file>` | Renders the README banner (1280×400) |
| `--benchmark <file>` | Draws every page 240 times without vsync and writes the average, 95th percentile and worst frame time per page |

## Keeping it smooth

Everything is drawn every frame, so nothing slow may run in a frame:

- Disk work is cached: whether a current build is installed (it hashes the translation inputs, ~70 ms) is checked
  on a thread when the install folder changes or a build ends; free space is read every two seconds.
- Animate sizes by transforming vertices (`fx::transform`), never by changing the font size: each new size makes
  ImGui rasterize the glyphs again.
- While the window is dragged or resized, Windows runs its own message loop; an event watch draws a frame on every
  move and resize event so the animation keeps going.

Reference numbers (`--benchmark`, installed copy, desktop PC): every page between 1.1 and 1.9 ms per frame.

## Distributing

- The launcher holds no Nintendo code or assets: the mascot, icon and all graphics are drawn in code, and the
  analysis tables contain only addresses and names.
- It is GPL-3.0-or-later (like Wii Party Recomp, which it builds on): the release workflow publishes it next to
  this repository's source, with SHA-256 checksums and build attestations.
- Signing the Windows launcher: see [docs/SIGNING.md](../../docs/SIGNING.md).
