import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from pathlib import Path

root = Path(__file__).resolve().parent.parent
TOOL_URL = "https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage"
TOOL_SHA256 = "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"
RUNTIME_URL = "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64"
RUNTIME_SHA256 = "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"

GAMES = {
    "rhf": {
        "name": "Rhythm Heaven Fever Recomp",
        "comment": "Build and play Rhythm Heaven Fever from your own disc",
        "binary": "rhf-recomp-launcher",
        "icon": "rhf-recomp",
        "icon_file": root / "launcher" / "rhf" / "res" / "rhf_launcher.png",
    },
}

DESKTOP = """[Desktop Entry]
Type=Application
Name={name}
Comment={comment}
Exec={binary}
Icon={icon}
Terminal=false
Categories=Game;
"""


def fetch(url, sha256, folder):
    target = folder / url.rsplit("/", 1)[1]
    if not target.exists() or hashlib.sha256(target.read_bytes()).hexdigest() != sha256:
        print(f"downloading {url}")
        folder.mkdir(parents=True, exist_ok=True)
        urllib.request.urlretrieve(url, target)
    digest = hashlib.sha256(target.read_bytes()).hexdigest()
    if digest != sha256:
        target.unlink()
        raise SystemExit(f"{target.name}: checksum mismatch {digest}")
    target.chmod(0o755)
    return target


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", choices=sorted(GAMES), default="rhf")
    parser.add_argument("--build", type=Path)
    parser.add_argument("--version", help="version shown in the launcher (default: the one in launcher/CMakeLists.txt)")
    parser.add_argument("--output", type=Path)
    arguments = parser.parse_args()
    if sys.platform != "linux":
        print("run this on Linux", file=sys.stderr)
        return 1
    game = GAMES[arguments.game]
    build = (arguments.build or root / "build" / f"launcher-linux-{arguments.game}").resolve()
    output = (arguments.output or root / "build" / f"{game['binary']}-x86_64.AppImage").resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    version = [f"-DWP_LAUNCHER_VERSION={arguments.version}"] if arguments.version else ["-UWP_LAUNCHER_VERSION"]
    subprocess.run(["cmake", "-S", str(root / "launcher"), "-B", str(build), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", f"-DWP_LAUNCHER_GAME={arguments.game}",
                    *version, "-UWP_LAUNCHER_BUILD"], check=True)
    subprocess.run(["cmake", "--build", str(build)], check=True)
    downloads = Path(tempfile.gettempdir()) / "recomp-appimage"
    tool = fetch(TOOL_URL, TOOL_SHA256, downloads)
    runtime = fetch(RUNTIME_URL, RUNTIME_SHA256, downloads)
    with tempfile.TemporaryDirectory() as work:
        app = Path(work) / "AppDir"
        (app / "usr" / "bin").mkdir(parents=True)
        binary = game["binary"]
        shutil.copy2(build / binary, app / "usr" / "bin" / binary)
        os.symlink(f"usr/bin/{binary}", app / "AppRun")
        (app / f"{binary}.desktop").write_text(DESKTOP.format(**game), encoding="utf-8")
        shutil.copy2(game["icon_file"], app / f"{game['icon']}{game['icon_file'].suffix}")
        output.unlink(missing_ok=True)
        environment = dict(os.environ, ARCH="x86_64", APPIMAGE_EXTRACT_AND_RUN="1")
        subprocess.run([str(tool), "--no-appstream", "--runtime-file", str(runtime), str(app), str(output)], check=True, env=environment)
    print(f"{output} ({output.stat().st_size / 1e6:.1f} MB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
