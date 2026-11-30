# Contributing to Rhythm Heaven Fever Recomp

Thanks for helping! Bug reports, rhythm game reports, fixes and launcher improvements are all welcome.

## Game data: the one hard rule

- **Never commit, attach or link Nintendo data**: `main.dol`, disc images (ISO, WBFS, RVZ and others), extracted
  files, textures, audio, saves, memory dumps, or screenshots and videos of the game in issues and pull requests that
  are meant to show its assets. Logs (`logs/game.log`) and launcher screenshots are fine.
- `games/*/disc/`, `games/*/extracted/`, `games/*/nand/`, `ref/` and `toolchain/` are ignored by git. Do not change
  those rules.
- Work only with your own copy of the game.

## Licensing

- Everything in this repository is **GPL-3.0-or-later**. By opening a pull request you confirm that you may license
  your contribution under it.
- Code from other projects needs a GPL-3.0-compatible license; record its origin, version, authors and license in
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and keep the original copyright lines.
- Never add leaked or proprietary SDK code, or code whose origin is unclear.

## Development setup

See [Build from source](README.md#build-from-source). In short, on Windows:

```powershell
python tools/fetch_toolchain.py
. .\tools\rhf_env.ps1
```

Before opening a pull request, run the tests (no game data needed):

```powershell
cmake -S . -B build/ci -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/ci --target runtime_tests translator_tests
ctest --test-dir build/ci --output-on-failure
```

For launcher changes, also check every page with `rhf-recomp-launcher --screenshot shots/page_` and the frame time
with `--benchmark bench.txt` (every page should stay well under 16 ms).

## Recompilation fidelity

- Do not replace game or SDK logic with stubs for convenience. Only hardware-bound code (context switches, real mode
  calls, cache operations) may be handled by the runtime, and each such handler must say why.
- Keep the translated game separate from PC features (resolution, input mapping, launcher).
- Changes to `recompiler/ppc/` must keep `translator_tests` passing; add cases to `tools/instruction_tests.py` for new
  instruction kinds.

## Style

- C++17, the formatting of the surrounding code (4 spaces, 160 columns), `-Wall -Wextra` clean.
- Comments explain *why*, not *what*. Keep them short.
- Python 3.11+, standard library only for anything the launcher runs.

## Pull requests

- One topic per pull request, with a short description of what changed and how you checked it.
- The tests run on every pull request and must pass. Releases are cut by maintainers by pushing a `vX.Y.Z` tag,
  which tests, builds and publishes exactly that commit; plain commits build nothing.
