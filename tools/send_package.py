#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tools/send_package.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Sends a signed application image to a screen that is waiting for a package (Update page, "Receive a package").

    python tools/send_package.py ADDRESS CODE synwave-hmi-X.Y.Z-esp32p4-app.bin

ADDRESS and CODE are the ones the screen shows. The signature is read from the .sig file next to the image. The screen
checks it and installs nothing until a person presses Install."""
import http.client
import sys
from pathlib import Path


def main(argv: list) -> int:
    if len(argv) != 4:
        print(__doc__)
        return 2
    address, code, image = argv[1], argv[2], Path(argv[3])
    signature = Path(str(image) + ".sig").read_text(encoding="ascii").strip()
    connection = http.client.HTTPConnection(address, 8480, timeout=120)
    connection.request("POST", "/update", body=image.read_bytes(), headers={
        "Content-Type": "application/octet-stream", "X-Synwave-File": image.name,
        "X-Synwave-Signature": signature, "X-Synwave-Code": code})
    answer = connection.getresponse()
    print(answer.status, answer.read().decode("utf-8", "replace").strip())
    return 0 if answer.status == 200 else 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
