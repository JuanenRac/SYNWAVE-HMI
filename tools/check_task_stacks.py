#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tools/check_task_stacks.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Checks, on the built program, that the largest stack frames of a task leave room in its stack.

The data of the screen is kept in large structures. When the frames of a task grow past its stack the display restarts
over and over at start, which no host test sees. This reads the disassembly and holds the sum of the named frames of
each task to half of its stack: the rest is for the calls below them (LVGL, the log, TLS).

    python3 tools/check_task_stacks.py <objdump> <program.elf> <sdkconfig>
"""
from __future__ import annotations

import re
import subprocess
import sys

NET_STACK = 16384  # main/net.cpp, the "server" task
JOBS_STACK = 12288  # main/app_main.cpp, the "jobs" task

# task: (stack in bytes, or the configuration key that holds it; the functions whose frames add up)
TASKS = {
    "main": ("CONFIG_ESP_MAIN_TASK_STACK_SIZE", ("app_main", "model_of")),
    "jobs": (JOBS_STACK, ("::work", "card_export_job", "card_import_job")),
    "server": (NET_STACK, ("net::(anonymous namespace)::run", "read_extra", "net::(anonymous namespace)::ask")),
}


def frames_of(disassembly: str) -> dict[str, int]:
    """Bytes each function takes from the stack on entry (RISC-V prologues)."""
    frames: dict[str, int] = {}
    name = None
    registers: dict[str, int] = {}
    seen = 0
    for line in disassembly.splitlines():
        head = re.match(r"^[0-9a-f]+ <(.*)>:$", line)
        if head:
            name, registers, seen = head.group(1), {}, 0
            frames[name] = 0
            continue
        parts = line.split("\t")
        if name is None or len(parts) < 3 or seen > 60:
            continue
        seen += 1
        op = parts[2].strip()
        args = parts[3].split("#")[0].strip().split(",") if len(parts) > 3 else []
        if op in ("add", "addi", "addi16sp", "c.addi16sp") and args:
            if args[0] == "sp" and args[-1].startswith("-"):
                frames[name] -= int(args[-1])
            elif len(args) == 3 and args[0] == "sp" and registers.get(args[2], 0) < 0:
                frames[name] -= registers[args[2]]
            elif len(args) == 3 and args[0] in registers and args[1] == args[0] and args[2].lstrip("-").isdigit():
                registers[args[0]] += int(args[2])
        elif op == "lui" and len(args) == 2:
            value = int(args[1], 16) << 12
            registers[args[0]] = value - (1 << 32) if value >= 1 << 31 else value
        elif op == "li" and len(args) == 2 and args[1].lstrip("-").isdigit():
            registers[args[0]] = int(args[1])
        elif op == "sub" and len(args) == 3 and args[0] == "sp":
            frames[name] += registers.get(args[2], 0)
    return frames


def largest(frames: dict[str, int], part: str) -> int:
    """The largest frame of the function itself (not of the lambdas inside it) whose name has this text."""
    pattern = re.compile(re.escape(part) + r"(\(|$)")
    sizes = [size for name, size in frames.items() if pattern.search(name) and "lambda" not in name]
    return max(sizes, default=0)


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    objdump, elf, config_path = sys.argv[1:4]
    listing = subprocess.run([objdump, "-d", "-C", elf], capture_output=True, text=True, errors="replace", check=True)
    frames = frames_of(listing.stdout)
    with open(config_path, encoding="utf-8") as handle:
        config = dict(line.strip().split("=", 1) for line in handle if line.startswith("CONFIG_") and "=" in line)
    failures = 0
    for task, (stack, functions) in TASKS.items():
        size = int(config[stack]) if isinstance(stack, str) else stack
        used = {name: largest(frames, name) for name in functions}
        total = sum(used.values())
        ok = total <= size // 2 and used[functions[0]] > 0
        failures += 0 if ok else 1
        detail = ", ".join(f"{name} {bytes_}" for name, bytes_ in used.items())
        print(f"{'ok  ' if ok else 'FAIL'} task {task}: {total} of {size} bytes in frames ({detail})")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
