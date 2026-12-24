#!/usr/bin/env python3
# =============================================================================
# SYNWAVE - tests/test_studio_parity.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The parity guard fails on what it is there to see: something new in Studio and a stale embedded catalog. It runs
against a made-up Studio and catalog, so it needs no other repository."""
import json
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import check_studio_parity as parity  # noqa: E402
import make_catalog  # noqa: E402

TYPES = """
/** What the server says. */
export interface SystemView {
  health: string; // a comment with { a brace
  extra?: { inner: number | null }[];
}
export interface Answer<T> { data: T }
"""


class ParityTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        base = Path(self.folder.name)
        self.studio, self.core = base / "studio", base / "core"
        (self.studio / "src" / "api").mkdir(parents=True)
        (self.core / "schemas" / "catalog").mkdir(parents=True)
        catalog = self.core / "schemas" / "catalog"
        (catalog / "settings.json").write_text(json.dumps({"settings": [{"id": "fm.{channel}.rds_ps"}]}), encoding="utf-8")
        (catalog / "quantities.json").write_text(json.dumps({"quantities": [{"id": "pa.vswr"}]}), encoding="utf-8")
        self.write("i18n.ts", 'export const AREAS = ["pa"] as const;')
        self.write("api/client.ts", 'request("GET", "/api/v1/system");')
        self.write("api/types.ts", "export interface SystemView { health: string }")
        self.build = make_catalog.build
        header = (ROOT / "core" / "catalog_data.hpp").read_text(encoding="utf-8")
        make_catalog.build = lambda core: (header.replace("\r\n", "\n"), 1)
        self.manifest = {"areas": {"pa": "Power"}, "types": {"SystemView": {"in": ["core/detail.hpp"]}}}

    def tearDown(self):
        make_catalog.build = self.build
        self.folder.cleanup()

    def write(self, name, text):
        (self.studio / "src" / name).write_text(text, encoding="utf-8")

    def problems(self):
        found, _, _ = parity.check(self.studio, self.core, self.manifest)
        # the routes of the screen that this made-up Studio does not have are not the subject here
        return [p for p in found if "of the screen:" not in p]

    def test_in_parity(self):
        self.assertEqual(self.problems(), [])

    def test_a_new_area_route_type_and_field_fail(self):
        self.write("i18n.ts", 'export const AREAS = ["pa", "logs"] as const;')
        self.write("api/client.ts", 'request("GET", `/api/v1/brand-new/${id}?x=1`);')
        self.write("api/types.ts", "export interface SystemView { health: string; brand_new: number }\n"
                                   "export interface Other { a: string }")
        found = "\n".join(self.problems())
        for expected in ("area logs", "/api/v1/brand-new/{}", "SystemView.brand_new", "type Other"):
            self.assertIn(expected, found)

    def test_a_reason_is_needed(self):
        self.manifest["routes_left_out"] = {"/api/v1/x": ""}
        self.assertIn("routes_left_out: /api/v1/x has no reason", self.problems())

    def test_a_stale_catalog_fails(self):
        make_catalog.build = lambda core: ("another header", 1)
        self.assertTrue(any("behind SYNWAVE-CORE" in p for p in self.problems()))

    def test_the_fields_of_a_type(self):
        types = parity.studio_types(TYPES)
        self.assertEqual(types["SystemView"], ["health", "extra", "extra.inner"])
        self.assertEqual(types["Answer"], ["data"])


if __name__ == "__main__":
    unittest.main()
