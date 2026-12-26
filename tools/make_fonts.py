#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tools/make_fonts.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Writes main/fonts/*.c: Inter for the Latin text and, for Japanese and Chinese, only the glyphs that
core/screen_text.hpp and core/catalog_data.hpp use. Needs node with lv_font_conv, @fontsource/inter, @fontsource/noto-sans-jp and
@fontsource/noto-sans-sc installed in the folder SYNWAVE_FONT_MODULES names (their node_modules), and fontTools. Install the @fontsource packages
at 5.2: with 5.3.2 lv_font_conv stops with "Data error"."""
import glob
import json
import os
import re
import subprocess
import sys

from fontTools.ttLib import TTFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "main", "fonts")
MODULES = os.environ.get("SYNWAVE_FONT_MODULES", os.path.join(ROOT, "node_modules"))
SIZES = {"s": 18, "m": 24, "l": 56}
LANGS = 8


def font_files(family: str) -> list:
    return sorted(glob.glob(os.path.join(MODULES, "@fontsource", family, "files", f"{family}-*-500-normal.woff")))


def slices(family: str, wanted: set) -> list:
    """(file, its glyphs among the wanted ones) until every wanted glyph has a file."""
    plan, missing = [], set(wanted)
    for path in font_files(family):
        cmap = TTFont(path).getBestCmap()
        mine = sorted(c for c in missing if ord(c) in cmap)
        if mine:
            plan.append((path, "".join(mine)))
            missing -= set(mine)
    if missing:
        sys.exit(f"{family} has no glyph for: " + "".join(sorted(missing)).encode("unicode_escape").decode())
    return plan


def convert(name: str, size: int, sources: list) -> None:
    command = ["node", os.path.join(MODULES, "lv_font_conv", "lv_font_conv.js")]
    for source in sources:
        command += source
    command += ["--size", str(size), "--bpp", "4", "--format", "lvgl", "--lv-include", "lvgl.h", "--no-compress",
                "--lv-font-name", name, "-o", os.path.join(OUT, name + ".c")]
    subprocess.run(command, check=True)
    path = os.path.join(OUT, name + ".c")
    with open(path, encoding="utf-8", newline="") as handle:
        body = handle.read()
    # the generator writes the command into the file, paths of this computer included: keep only the file names
    body = re.sub(r"(--font|-o) [^\s]*?[\\/]([^\\/\s]+)(?=\s)", r"\1 \2", body)
    with open(path, "w", encoding="utf-8", newline="") as handle:
        handle.write(body)


def check_versions() -> None:
    """lv_font_conv does not convert the files of @fontsource 5.3: only 5.2 is taken."""
    for package in ("inter", "noto-sans-jp", "noto-sans-sc"):
        with open(os.path.join(MODULES, "@fontsource", package, "package.json"), encoding="utf-8") as handle:
            version = json.load(handle)["version"]
        if not version.startswith("5.2."):
            sys.exit(f"@fontsource/{package} {version} is installed: install 5.2 (npm install @fontsource/{package}@5.2)")


def main() -> int:
    check_versions()
    text = ""
    for name in ("screen_text.hpp", "catalog_data.hpp", "phone_text.hpp"):
        with open(os.path.join(ROOT, "core", name), encoding="utf-8") as handle:
            text += handle.read() + "\n"
    literal = re.compile(r'"((?:[^"\\]|\\.)*)"')
    rows = [literal.findall(line) for line in text.splitlines() if line.startswith('    {"')]
    rows = [row for row in rows if len(row) == 1 + LANGS]
    if not rows:
        sys.exit("no text row found in core/screen_text.hpp")
    os.makedirs(OUT, exist_ok=True)
    inter = os.path.join(MODULES, "@fontsource", "inter", "files", "inter-latin-500-normal.woff")
    inter_ext = os.path.join(MODULES, "@fontsource", "inter", "files", "inter-latin-ext-500-normal.woff")
    basic = ["--font", inter, "-r", "0x20-0xFF,0x2014,0x2018-0x201F,0x2022,0x2026"]
    extended = ["--font", inter_ext, "-r", "0x100-0x17F"]
    for tag, size in SIZES.items():
        convert(f"synwave_font_latin_{tag}", size, [basic, extended])
    # the CJK languages, and the two language names written in them, which every font must be able to draw
    names = {c for c in "日本語中文"}
    for column, lang, family in ((6, "ja", "noto-sans-jp"), (7, "zh", "noto-sans-sc")):
        wanted = {c for row in rows for c in row[column] if ord(c) >= 0x2E80}
        wanted |= names if lang == "ja" else set("中文")
        plan = [["--font", path, "--symbols", symbols] for path, symbols in slices(family, wanted)]
        for tag, size in SIZES.items():
            convert(f"synwave_font_{lang}_{tag}", size, [["--font", inter, "-r", "0x20-0x7F,0xB0,0xB5,0x2014,0x2026"], *plan])
    # the language list shows each name in its own letters, whatever the language of the screen
    plan = [["--font", path, "--symbols", symbols] for path, symbols in slices("noto-sans-jp", set("日本語"))]
    plan += [["--font", path, "--symbols", symbols] for path, symbols in slices("noto-sans-sc", set("中文"))]
    convert("synwave_font_names", SIZES["m"], [basic, *plan])
    print("FONTS=OK", len(os.listdir(OUT)), "files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
