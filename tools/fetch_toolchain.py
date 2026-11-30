#!/usr/bin/env python3
"""Downloads the portable Windows build tools into toolchain/ and checks each against its pinned SHA-256.

    python tools/fetch_toolchain.py

These are the same versions the launcher installs (launcher/src/toolchain.cpp): MinGW-w64 GCC 15.2 (nuwen.net
20.0), Ninja 1.13.2 and nodtool 1.4.4. Python and CMake are expected on the system. Afterwards, load them into a
PowerShell session with `. .\\tools\\rhf_env.ps1`. On Linux, install the tools with the package manager instead
(see README.md).
"""
import hashlib
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLCHAIN = ROOT / "toolchain"
DOWNLOADS = TOOLCHAIN / "_downloads"

PACKAGES = [
    ("nodtool", "https://github.com/encounter/nod/releases/download/v1.4.4/nodtool-windows-x86_64.exe",
     "fb3203a68a59fa19ba9de0aa2f8c339396b6e4c5f9274d0858d302074cdedf8b"),
    ("ninja", "https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip",
     "07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65"),
    ("mingw", "https://nuwen.net/files/mingw/mingw-20.0.exe",
     "bce8bdaa095848561488d34fd80371a1f36eb0a590202eb534f32e026e5cd8ef"),
]


def download(url, sha256):
    target = DOWNLOADS / url.rsplit("/", 1)[1]
    if not target.exists() or hashlib.sha256(target.read_bytes()).hexdigest() != sha256:
        print(f"downloading {url}")
        DOWNLOADS.mkdir(parents=True, exist_ok=True)
        urllib.request.urlretrieve(url, target)
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    if digest != sha256:
        target.unlink()
        raise SystemExit(f"{target.name}: SHA-256 {digest} does not match {sha256}")
    return target


def main():
    if sys.platform != "win32":
        print("this script sets up the Windows toolchain; on Linux use your package manager", file=sys.stderr)
        return 1
    for name, url, sha256 in PACKAGES:
        folder = TOOLCHAIN / name
        archive = download(url, sha256)
        if folder.exists():
            print(f"{name}: already in {folder}")
            continue
        folder.mkdir(parents=True)
        if name == "nodtool":
            shutil.copy2(archive, folder / "nodtool.exe")
        elif name == "ninja":
            with zipfile.ZipFile(archive) as package:
                package.extractall(folder)
        else:
            subprocess.run([str(archive), "-y", f"-o{folder}"], check=True)
        print(f"{name}: installed in {folder}")
    shutil.rmtree(DOWNLOADS, ignore_errors=True)
    print("done; load it with:  . .\\tools\\rhf_env.ps1")
    return 0


if __name__ == "__main__":
    sys.exit(main())
