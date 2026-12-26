"""SYNWAVE-HMI - cards of more than 32 GB come formatted exFAT: the firmware is built with a FatFs that reads it.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(name: str) -> str:
    return (ROOT / name).read_text(encoding="utf-8")


class ExFatTest(unittest.TestCase):
    def test_the_component_of_the_project_has_exfat_on(self):
        self.assertRegex(read("components/fatfs/src/ffconf.h"), re.compile(r"^#define FF_FS_EXFAT\s+1\b", re.M))
        self.assertIn("CONFIG_FATFS_LFN_HEAP=y", read("sdkconfig.defaults").splitlines())

    def test_the_firmware_does_not_compile_without_it(self):
        self.assertIn("static_assert(FF_FS_EXFAT == 1", read("main/sd_card.cpp"))


if __name__ == "__main__":
    unittest.main()
