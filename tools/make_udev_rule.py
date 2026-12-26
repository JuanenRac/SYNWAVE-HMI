#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tools/make_udev_rule.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Writes the udev rule of the display for the physical USB port it is plugged into.

It reads the port from udev (the property ID_PATH of the serial device with the identifiers of the display) or takes
it from --port, and fills core/link/99-synwave-hmi.rules. It changes nothing on the computer: copy the result to
/etc/udev/rules.d/ yourself. With no display or with more than one it stops and writes nothing."""
import argparse
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATE = os.path.join(ROOT, "core", "link", "99-synwave-hmi.rules")
VENDOR, PRODUCT = "303a", "1001"
PORT = re.compile(r"[A-Za-z0-9_.:-]+")


def properties(device: str) -> dict:
    out = subprocess.run(["udevadm", "info", "-q", "property", "-n", device], capture_output=True, text=True, check=False)
    return dict(line.split("=", 1) for line in out.stdout.splitlines() if "=" in line)


def ports(devices: list, read=properties) -> list:
    """The physical ports of the serial devices that have the identifiers of the display."""
    found = []
    for device in devices:
        known = read(device)
        if known.get("ID_VENDOR_ID") == VENDOR and known.get("ID_MODEL_ID") == PRODUCT and known.get("ID_PATH"):
            found.append(known["ID_PATH"])
    return sorted(set(found))


def rule(template: str, port: str) -> str:
    if not PORT.fullmatch(port):
        raise ValueError("not a USB port path: " + repr(port))
    lines = [line for line in template.splitlines() if line.startswith("SUBSYSTEM==")]
    if len(lines) != 1 or "@PORT@" not in lines[0]:
        raise ValueError("the template has no rule to fill")
    return "# SYNWAVE display on one physical USB port. Written by tools/make_udev_rule.py.\n" + lines[0].replace("@PORT@", port) + "\n"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--port", help="ID_PATH of the port; without it the plugged display is looked for")
    parser.add_argument("--out", help="file to write; without it the rule is printed")
    args = parser.parse_args(argv)
    port = args.port
    if port is None:
        found = ports(sorted(glob.glob("/dev/ttyACM*")))
        if len(found) != 1:
            print(f"{len(found)} displays found: plug only the display in, or give --port", file=sys.stderr)
            return 1
        port = found[0]
    with open(TEMPLATE, encoding="utf-8") as handle:
        template = handle.read()
    try:
        text = rule(template, port)
    except ValueError as error:
        print(error, file=sys.stderr)
        return 1
    if args.out is None:
        sys.stdout.write(text)
    else:
        with open(args.out, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
