#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tests/screens/ppm_to_png.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Turns the PPM pictures of the screen simulator into PNG files. Usage: ppm_to_png.py SHOTS_DIR OUT_DIR (needs Pillow)."""
import sys
from pathlib import Path

from PIL import Image


def main(argv: list) -> int:
    files = sorted(Path(argv[1]).glob("*.ppm"))
    out = Path(argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for ppm in files:
        with Image.open(ppm) as image:
            image.convert("RGB").save(out / (ppm.stem + ".png"), optimize=True)
    print(f"PNG={'PASS' if files else 'FAIL'} pictures={len(files)}")
    return 0 if files else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
