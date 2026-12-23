#!/usr/bin/env python3
"""package_desktop.py: what the macOS bundle must not carry."""
from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import package_desktop  # noqa: E402


class DropRuntimeEntries(unittest.TestCase):
    def test_player_data_is_dropped_and_the_rest_stays(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            resources = Path(tmp) / "client.app" / "Contents" / "Resources"
            for name in ("conf/clientoptions.json", "characterdata/1/x.json", "minimap/a.bin", "qt.conf"):
                path = resources / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("x")
            package_desktop.drop_runtime_entries(Path(tmp) / "client.app")
            self.assertEqual([p.name for p in resources.iterdir()], ["qt.conf"])


if __name__ == "__main__":
    unittest.main()
