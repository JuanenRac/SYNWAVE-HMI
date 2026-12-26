#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tests/test_udev_rule.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The udev rule of the display is tied to one physical port and never to the identifiers alone."""
import os
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import make_udev_rule  # noqa: E402

DISPLAY = {"ID_VENDOR_ID": "303a", "ID_MODEL_ID": "1001", "ID_PATH": "platform-xhci-hcd.0-usb-0:1:1.0"}


def template() -> str:
    with open(make_udev_rule.TEMPLATE, encoding="utf-8") as handle:
        return handle.read()


class UdevRule(unittest.TestCase):
    def test_the_shipped_rule_looks_at_vendor_product_and_port(self):
        active = [line for line in template().splitlines() if line.strip() and not line.startswith("#")]
        self.assertEqual(len(active), 1)
        for part in ('ENV{ID_PATH}=="@PORT@"', 'idVendor}=="303a"', 'idProduct}=="1001"', 'MODE="0660"'):
            self.assertIn(part, active[0])

    def test_the_port_is_filled_in(self):
        text = make_udev_rule.rule(template(), DISPLAY["ID_PATH"])
        self.assertIn('ENV{ID_PATH}=="platform-xhci-hcd.0-usb-0:1:1.0"', text)
        self.assertNotIn("@PORT@", text)

    def test_a_port_that_would_change_the_rule_is_refused(self):
        for bad in ('a", RUN+="x', "a b", "", "a\nb"):
            with self.assertRaises(ValueError):
                make_udev_rule.rule(template(), bad)

    def test_only_the_display_is_taken(self):
        devices = {"/dev/ttyACM0": {**DISPLAY, "ID_MODEL_ID": "4001"}, "/dev/ttyACM1": DISPLAY, "/dev/ttyACM2": {}}
        self.assertEqual(make_udev_rule.ports(sorted(devices), devices.get), [DISPLAY["ID_PATH"]])

    def test_two_displays_are_two_ports(self):
        devices = {"a": DISPLAY, "b": {**DISPLAY, "ID_PATH": "other"}}
        self.assertEqual(len(make_udev_rule.ports(sorted(devices), devices.get)), 2)


if __name__ == "__main__":
    unittest.main()
