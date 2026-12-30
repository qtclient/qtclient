#!/usr/bin/env python3
"""package_desktop.py: what the macOS bundle must not carry."""
from __future__ import annotations

import shutil
import subprocess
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


@unittest.skipUnless(sys.platform == "darwin" and shutil.which("cc"), "needs the macOS linker")
class MacosBinary(unittest.TestCase):
    def build(self, tmp: str, minimum: str, *rpaths: str) -> Path:
        source, binary = Path(tmp) / "main.c", Path(tmp) / "program"
        source.write_text("int main(void) { return 0; }")
        subprocess.run(["cc", f"-mmacosx-version-min={minimum}", "-Wl,-headerpad_max_install_names",
                        *(f"-Wl,-rpath,{rpath}" for rpath in rpaths), str(source), "-o", str(binary)], check=True)
        return binary

    def test_the_kit_of_another_folder_is_replaced_by_the_bundle(self) -> None:
        for kept in ((), ("@loader_path/../Frameworks",)):
            with tempfile.TemporaryDirectory() as tmp:
                binary = self.build(tmp, "13.0", "/gone/runner 1/Qt/lib", *kept)
                with self.assertRaises(SystemExit):
                    package_desktop.macos_check_binary(binary)
                package_desktop.macos_bundle_rpaths(binary, package_desktop.MACOS_BUNDLE_RPATH)
                self.assertEqual(package_desktop.macos_load_commands(binary)[0],
                                 list(kept) or [package_desktop.MACOS_BUNDLE_RPATH])
                package_desktop.macos_check_binary(binary)

    def test_a_program_for_a_newer_macos_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            binary = self.build(tmp, "15.0", package_desktop.MACOS_BUNDLE_RPATH)
            with self.assertRaises(SystemExit):
                package_desktop.macos_check_binary(binary)


if __name__ == "__main__":
    unittest.main()
