# games/rhf: Rhythm Heaven Fever (USA, SOME01)

The game-specific part of the project. Everything else (engine, recompiler, launcher) is shared code; this folder
tells it which game to build. No game data lives here.

| File | What |
| :--- | :--- |
| `game.toml` | Name, disc path, SDK addresses and the SHA-256 of the supported `main.dol` |
| `game.cpp` | Window title, data folders and Discord presence text for the engine |
| `CMakeLists.txt` | Builds `rhf` from the generated code in `build/rhf/generated` |
| `analysis/dol_functions.csv` | Every function of `main.dol`: address and size (8,103) |
| `analysis/symbols.csv` | Function names (5,588), including the OS functions the engine looks up |
| `analysis/hle_functions.csv` | Functions the runtime replaces: real mode calls, context switches, panics |
| `analysis/dsp_ucode.csv` | Where the AX DSP microcode sits in `main.dol` and its checksum |
| `res/` | Icon of the game executable (original artwork) |

Ignored by git and created locally: `disc/` (your image), `extracted/`, `nand/` (saves), `backups/`, `settings.ini`.

## Notes

- The tables come from the [decompilation](https://github.com/conhlee/rhf) (CC0) through
  `tools/rhf_import_analysis.py`. Names are used as they are, except `__start` → `entry`, `RealMode` →
  `OSRealModeCall` and `SelectThread` → `OSSelectThread`, which the engine looks up by those names (same sizes as
  the SDK functions in Wii Party).
- The game never links `setjmp`/`longjmp`, and ships no REL modules: everything is in `main.dol`.
- The AX microcode (`revolution/ax/DSPCode.c`, 0x80302C00, 0x2000 bytes) is byte-identical to Wii Party's
  (checksum `bc128f9d`), so the engine's verified DSP path applies unchanged.
- The game supports 16:9 itself (`SCGetAspectRatio`); the engine's default system settings select it.
- Of the 219 indirect jumps the recompiler cannot resolve statically, 217 load a function pointer, one is
  `OSExec`'s jump and one a C++ pointer-to-member call (`tools/classify_jumps.py`): none is a hidden `switch`.
