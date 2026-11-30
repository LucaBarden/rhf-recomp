#!/usr/bin/env python3
"""Builds the analysis tables of Rhythm Heaven Fever from the community decompilation.

    python tools/rhf_import_analysis.py [--decomp ref/rhf-decomp] [--dol games/rhf/extracted/sys/main.dol]

The decompilation (https://github.com/conhlee/rhf) lists every function of the USA executable (SOME01)
in config/SOME01/symbols.txt with its address and size. This script turns that list into the files the
recompiler reads from games/rhf/analysis:

    dol_functions.csv   every function (address, size)
    symbols.csv         every named function; the OS and SDK names the runtime needs must be present
    dsp_ucode.csv       where the AX DSP microcode sits in main.dol (only when --dol is given)

With --dol the executable is also checked against the decompilation's SHA-1, and its SHA-256 is printed
so it can be added to games/rhf/game.toml. No game code is read into the output, only addresses and names.
"""
import argparse
import csv
import hashlib
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "recompiler"))
import dol as dol_module  # noqa: E402

VERSION = "SOME01"
SYMBOL = re.compile(r"^(\S+) = (\.\w+):0x([0-9A-Fa-f]{8}); // (.*)$")
SIZE = re.compile(r"\bsize:0x([0-9A-Fa-f]+)\b")
GENERATED_NAME = re.compile(r"^(fn|func|lbl)_[0-9A-Fa-f]{8}$")

# Names the engine or the recompiler look up by name: the engine calls OSSelectThread
# (engine/src/core/interrupts.cpp), recomp.py treats calls to OSSaveContext specially, and the HLE
# handlers in engine/src/core/hle.cpp replace the functions listed in HLE.
REQUIRED = ["entry", "main", "OSSaveContext", "OSSelectThread"]
# Replaced by runtime handlers (engine/src/core/hle.cpp). setjmp and longjmp
# are optional: the decompilation has no setjmp unit, so RHF probably never links them.
HLE = ["OSRealModeCall", "OSLoadContext", "OSSwitchFiber", "OSPanic"]
OPTIONAL = ["setjmp", "longjmp"]
# Decompilation names that differ from the names the runtime uses (checked by size against the same SDK functions in Wii Party:
# RealMode 0x18 = OSRealModeCall, SelectThread 0x22C = OSSelectThread).
ALIASES = {"__start": "entry", "RealMode": "OSRealModeCall", "SelectThread": "OSSelectThread"}

# revolution/ax/DSPCode.c: the .data range that holds the AX microcode (from config/SOME01/splits.txt).
AX_UCODE_ADDRESS = 0x80302C00
AX_UCODE_SIZE = 0x2000


def read_symbols(path):
    functions = {}
    names = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        match = SYMBOL.match(line)
        if not match or "type:function" not in match.group(4):
            continue
        name, address = match.group(1), int(match.group(3), 16)
        size = SIZE.search(match.group(4))
        if size is None:
            raise SystemExit(f"function without size in {path}: {line}")
        functions[address] = int(size.group(1), 16)
        name = ALIASES.get(name, name)
        if not GENERATED_NAME.match(name):
            names[address] = name
    return functions, names


def ucode_checksum(data):
    value = 0
    for byte in data:
        value = ((value * 31) ^ byte) & 0xFFFFFFFF
    return value


def file_offset(dol, address):
    for section in dol.sections:
        if section.address <= address < section.address + section.size:
            return section.file_offset + address - section.address
    raise SystemExit(f"0x{address:08x} is not inside any section of main.dol")


def write_csv(path, header, rows):
    with open(path, "w", newline="", encoding="utf-8") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--decomp", default=str(ROOT / "ref" / "rhf-decomp"))
    parser.add_argument("--dol", default=str(ROOT / "games" / "rhf" / "extracted" / "sys" / "main.dol"))
    parser.add_argument("--out", default=str(ROOT / "games" / "rhf" / "analysis"))
    args = parser.parse_args()

    config = Path(args.decomp) / "config" / VERSION
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    functions, names = read_symbols(config / "symbols.txt")
    by_name = {}
    for address, name in names.items():
        by_name.setdefault(name, []).append(address)
    missing = [name for name in REQUIRED + HLE if name not in by_name]
    if missing:
        raise SystemExit(f"the decompilation does not name these runtime functions: {', '.join(missing)}")
    ambiguous = [name for name in REQUIRED + HLE + OPTIONAL if len(by_name.get(name, [])) > 1]
    if ambiguous:
        raise SystemExit(f"these runtime functions are named more than once: {', '.join(ambiguous)}")
    absent = [name for name in OPTIONAL if name not in by_name]
    if absent:
        print(f"not in the decompilation (fine if the game never links them): {', '.join(absent)}")
    write_csv(out / "hle_functions.csv", ["name"],
              [(name,) for name in HLE + [name for name in OPTIONAL if name == "longjmp" and name in by_name]])

    write_csv(out / "dol_functions.csv", ["address", "size"],
              [(f"0x{address:08x}", size) for address, size in sorted(functions.items())])
    write_csv(out / "symbols.csv", ["address", "name"],
              [(f"0x{address:08x}", name) for address, name in sorted(names.items())])
    print(f"functions {len(functions)}, named {len(names)}")
    for name in REQUIRED + HLE:
        print(f"  {name:<16} 0x{by_name[name][0]:08x}")

    dol_path = Path(args.dol)
    if not dol_path.exists():
        print(f"{dol_path} not found: dsp_ucode.csv and the disc check are skipped until the disc is extracted")
        return
    data = dol_path.read_bytes()
    expected_sha1 = (config / "build.sha1").read_text(encoding="utf-8").split()[0]
    actual_sha1 = hashlib.sha1(data).hexdigest()
    if actual_sha1 != expected_sha1:
        raise SystemExit(f"{dol_path} is not the USA (SOME01) executable the decompilation describes "
                         f"(SHA-1 {actual_sha1}, expected {expected_sha1})")
    dol = dol_module.parse(data)
    offset = file_offset(dol, AX_UCODE_ADDRESS)
    blob = data[offset:offset + AX_UCODE_SIZE]
    write_csv(out / "dsp_ucode.csv", ["name", "dol_offset", "size", "checksum"],
              [("ax", f"{offset:x}", f"{AX_UCODE_SIZE:x}", f"{ucode_checksum(blob):08x}")])
    print(f"AX microcode at file offset 0x{offset:x}, checksum {ucode_checksum(blob):08x}")
    print(f"main.dol SHA-256 {hashlib.sha256(data).hexdigest()} (add it under [versions] in games/rhf/game.toml)")


if __name__ == "__main__":
    main()
