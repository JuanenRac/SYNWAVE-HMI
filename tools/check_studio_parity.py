#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tools/check_studio_parity.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Parity of the screen with SYNWAVE-STUDIO: every area, route and reading of Studio is on the screen or is left out
with a reason (tools/studio_parity.json), every route of the screen that Studio does not use has a reason too, and the
catalog embedded in the screen is the one of SYNWAVE-CORE.

    python3 tools/check_studio_parity.py PATH_TO_SYNWAVE_STUDIO PATH_TO_SYNWAVE_CORE

It reads the sources, builds nothing and needs no package. Something new in Studio makes it fail until the screen has it
or the list says why not."""
import json
import re
import sys
from pathlib import Path

import make_catalog

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "tools" / "studio_parity.json"
# The files of the screen that talk to the server or name what it says. The generated catalog and the texts are not code
# that reads anything.
SCREEN_SOURCES = ("main/*.cpp", "main/*.hpp", "core/*.hpp", "core/link/*.hpp", "core/link/*.cpp")
GENERATED = {"catalog_data.hpp"}


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8").replace("\r\n", "\n")


def without_comments(text: str) -> str:
    """The text without // and /* */ comments; what is inside quotes stays."""
    pattern = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|`(?:\\.|[^`\\])*`|//[^\n]*|/\*.*?\*/', re.S)
    return pattern.sub(lambda m: " " if m.group(0).startswith("/") else m.group(0), text)


def route_of(literal: str) -> str:
    """A path of the API with every variable part as {} and without its query."""
    path = re.sub(r"\$\{[^{}]*\}", "{}", literal).split("?")[0]
    return path


def studio_routes(studio: Path) -> set:
    found = set()
    for source in sorted((studio / "src" / "api").glob("*.ts")):
        if ".test." in source.name:
            continue
        text = without_comments(read(source))
        for literal in re.findall(r'"(/api/[^"\n]*)"|`(?:\$\{this\.base\}|\$\{base\})?(/api/[^`]*)`', text):
            path = route_of(literal[0] or literal[1])
            if not path.endswith("/"):
                found.add(path)
        if "/ws`" in text:
            found.add("/ws")
    return found


def screen_code(files=None) -> str:
    paths = [p for pattern in SCREEN_SOURCES for p in sorted(ROOT.glob(pattern)) if p.name not in GENERATED]
    if files is not None:
        paths = [ROOT / name for name in files]
    return "\n".join(without_comments(read(p)) for p in paths)


def screen_routes() -> set:
    return {route_of(literal) for literal in re.findall(r'"(/api/[^"\n]*)"', screen_code())}


def studio_types(text: str) -> dict:
    """The object types of src/api/types.ts, each with the paths of its fields: {"Name": ["a", "a.b", ...]}."""
    text = without_comments(text)
    types = {}
    for start in re.finditer(r"export (?:interface (\w+)(?:<\w+>)?(?:\s+extends [\w, <>]+)?|type (\w+)\s*=)\s*\{", text):
        name = start.group(1) or start.group(2)
        fields, stack, pending, depth, at = [], [], None, 1, start.end()
        token = re.compile(r'"(?:\\.|[^"\\])*"|(\w+)\??\s*:|\{|\}')
        while depth > 0:
            match = token.search(text, at)
            if match is None:
                raise ValueError(f"unclosed type {name}")
            at = match.end()
            if match.group(1):
                pending = match.group(1)
                fields.append(".".join([s for s in stack if s] + [pending]))
            elif match.group(0) == "{":
                stack.append(pending)
                pending = None
                depth += 1
            elif match.group(0) == "}":
                depth -= 1
                pending = None
                if stack and depth > 0:
                    stack.pop()
        types[name] = list(dict.fromkeys(fields))
    return types


def list_of(text: str, name: str) -> list:
    """The words of `export const NAME = [...]`."""
    found = re.search(r"export const %s\b[^=]*=\s*\[(.*?)\]" % name, without_comments(text), re.S)
    return re.findall(r'"([^"]*)"', found.group(1)) if found else []


def reason_missing(entry) -> bool:
    return not isinstance(entry, str) or len(entry.strip()) < 10


def check(studio: Path, core: Path, manifest: dict) -> tuple:
    """(problems, notes, counts). A problem fails; a note is something of the list that Studio does not have."""
    problems, notes, counts = [], [], {}
    for section in ("areas_left_out", "routes_left_out", "screen_routes_alone", "types_left_out", "groups_left_out"):
        for key, why in manifest.get(section, {}).items():
            if reason_missing(why):
                problems.append(f"{section}: {key} has no reason")

    # areas of the menu
    i18n = read(studio / "src" / "i18n.ts")
    areas = list_of(i18n, "AREAS")
    if not areas:
        problems.append("AREAS not found in src/i18n.ts of Studio")
    pages = re.search(r"enum class Page \{([^}]*)\}", read(ROOT / "main" / "ui.hpp"))
    pages = {p.strip() for p in pages.group(1).split(",") if p.strip()} if pages else set()
    shown, left = manifest.get("areas", {}), manifest.get("areas_left_out", {})
    for area in areas:
        if area in shown:
            if shown[area] not in pages:
                problems.append(f"area {area}: the screen has no page {shown[area]}")
        elif area not in left:
            problems.append(f"area {area} of Studio: neither a page of the screen nor left out with a reason")
    notes += [f"area {a} is not in Studio" for a in list(shown) + list(left) if a not in areas]
    counts["areas"] = len(areas)

    # routes
    theirs, ours = studio_routes(studio), screen_routes()
    if not theirs:
        problems.append("no route found in src/api of Studio")
    left = manifest.get("routes_left_out", {})
    for path in sorted(theirs):
        if path in ours:
            if path in left:
                problems.append(f"route {path}: the screen uses it, take it out of routes_left_out")
        elif path not in left:
            problems.append(f"route {path} of Studio: neither used by the screen nor left out with a reason")
    notes += [f"route {p} is not in Studio" for p in left if p not in theirs]
    alone = manifest.get("screen_routes_alone", {})
    for path in sorted(ours - theirs):
        if path not in alone:
            problems.append(f"route {path} of the screen: Studio does not use it and there is no reason")
    notes += [f"route {p} is now used by Studio too" for p in alone if p in theirs]
    counts["routes"] = len(theirs)

    # readings and settings: the fields of the answers
    types_text = read(studio / "src" / "api" / "types.ts")
    types = studio_types(types_text)
    read_by_screen, whole = manifest.get("types", {}), manifest.get("types_left_out", {})
    total = 0
    with open(core / "schemas" / "catalog" / "settings.json", encoding="utf-8") as handle:
        settings = {item["id"] for item in json.load(handle)["settings"]}
    for name, fields in sorted(types.items()):
        if name in whole:
            continue
        rule = read_by_screen.get(name)
        if rule is None:
            problems.append(f"type {name} of Studio: neither read by the screen nor left out with a reason")
            continue
        code = screen_code(rule.get("in"))
        out = rule.get("left_out", {})
        mapped = rule.get("settings", {})
        for key, why in out.items():
            if reason_missing(why):
                problems.append(f"{name}.{key} is left out without a reason")
        for field in fields:
            total += 1
            parts = field.split(".")
            if any(".".join(parts[:i]) in out for i in range(1, len(parts) + 1)):
                continue
            if field in mapped:
                if mapped[field] not in settings:
                    problems.append(f"{name}.{field}: the catalog has no setting {mapped[field]}")
            elif "in" not in rule or f'"{parts[-1]}"' not in code:
                problems.append(f"{name}.{field} of Studio: the screen does not read it and it is not left out")
        notes += [f"{name}.{k} is not in Studio" for k in list(out) + list(mapped) if k not in fields]
    notes += [f"type {n} is not in Studio" for n in list(read_by_screen) + list(whole) if n not in types]
    counts["fields"] = total

    # lists of words: the screen says each one
    for name, files in manifest.get("words", {}).items():
        words = list_of(types_text, name)
        if not words:
            notes.append(f"list {name} is not in Studio")
        code = screen_code(files)
        problems += [f"{name}: the screen does not know {w}" for w in words if f'"{w}"' not in code]

    # groups of quantities of the catalog: each one on the page of the amplifier and the power
    with open(core / "schemas" / "catalog" / "quantities.json", encoding="utf-8") as handle:
        quantities = json.load(handle)["quantities"]
    parts = re.search(r"kPowerParts\{\{(.*?)\}\};", without_comments(read(ROOT / "core" / "readings_view.hpp")), re.S)
    prefixes = set(re.findall(r'"([a-z_]+)\."', parts.group(1))) if parts else set()
    left = manifest.get("groups_left_out", {})
    for group in sorted({q["id"].split(".")[0] for q in quantities}):
        if group not in prefixes and group not in left:
            problems.append(f"quantity group {group}: not on the screen and not left out with a reason")

    # the catalog the screen carries
    header = ROOT / "core" / "catalog_data.hpp"
    body, count = make_catalog.build(str(core))
    if read(header) != body:
        problems.append("core/catalog_data.hpp is behind SYNWAVE-CORE: run tools/make_catalog.py and tools/make_fonts.py")
    counts["quantities"] = count
    counts["settings"] = len(settings)
    return problems, notes, counts


def main(argv: list) -> int:
    if len(argv) != 3:
        sys.exit(__doc__)
    problems, notes, counts = check(Path(argv[1]), Path(argv[2]), json.loads(read(MANIFEST)))
    for note in notes:
        print("note:", note)
    for problem in problems:
        print("PARITY:", problem)
    print(f"PARITY={'FAIL' if problems else 'PASS'} " + " ".join(f"{k}={v}" for k, v in counts.items()))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
