#!/usr/bin/env python3
"""Renders the README banner and launcher screenshots with the launcher itself (all artwork is drawn in code).

    python tools/render_readme_images.py [--launcher build/launcher-rhf/rhf-recomp-launcher.exe]

The screenshots use the launcher's sample data (no real paths or hardware) and English text.
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMAGES = ROOT / "docs" / "images"
PAGES = {0: "launcher-home", 2: "launcher-files", 3: "launcher-setup", 4: "launcher-convert", 6: "launcher-done", 7: "launcher-play",
         8: "launcher-settings"}


def main():
    parser = argparse.ArgumentParser()
    default = ROOT / "build" / "launcher-rhf" / ("rhf-recomp-launcher.exe" if sys.platform == "win32" else "rhf-recomp-launcher")
    parser.add_argument("--launcher", type=Path, default=default)
    arguments = parser.parse_args()
    IMAGES.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(arguments.launcher), "--banner", str(IMAGES / "banner.png")], check=True, timeout=120)
    with tempfile.TemporaryDirectory() as work:
        prefix = Path(work) / "page_"
        subprocess.run([str(arguments.launcher), "--screenshot", str(prefix), "--language", "en"], check=True, timeout=300)
        for page, name in PAGES.items():
            (Path(work) / f"page_{page}.png").replace(IMAGES / f"{name}.png")
    print(f"images written to {IMAGES}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
