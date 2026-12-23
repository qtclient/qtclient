#!/usr/bin/env python3
"""Launcher installers: the staged configuration and what each installer carries."""
from __future__ import annotations

import io
import json
import shutil
import struct
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import package_launcher as pl  # noqa: E402

BRAND = {"id": "demo", "productName": "Demo", "productOrg": "Demo Org", "productUrl": "https://demo.invalid/",
         "defaultCdn": "https://cdn.demo.invalid"}


class PackageLauncher(unittest.TestCase):
    def setUp(self) -> None:
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp)
        pack = self.tmp / "mods" / "demo"
        (pack / "images" / "launcher").mkdir(parents=True)
        (pack / "native").mkdir()
        (pack / "brand.json").write_text(json.dumps(BRAND))
        (pack / "launcher.json").write_text("{}")
        (pack / "mod.json").write_text("{}")
        (pack / "native" / "mod.so").write_bytes(b"client only")
        (pack / "images" / "launcher" / "TibiaLogo_QT.png").write_bytes(b"png")
        self.tree = self.tmp / "tree"
        self.tree.mkdir()

    def stage(self) -> None:
        pl.stage_configuration(self.tree, self.tree, self.tmp / "mods", None)

    def test_stages_only_what_the_launcher_reads(self) -> None:
        self.stage()
        files = sorted(p.relative_to(self.tree).as_posix() for p in self.tree.rglob("*") if p.is_file())
        self.assertEqual(files, ["mods/demo/brand.json", "mods/demo/images/launcher/TibiaLogo_QT.png",
                                 "mods/demo/launcher.json", "mods/demo/mod.json"])

    def test_refuses_a_launcher_without_configuration(self) -> None:
        with self.assertRaises(SystemExit):
            pl.stage_configuration(self.tree, self.tree, None, None)
        (self.tmp / "mods" / "demo" / "brand.json").unlink()
        with self.assertRaises(SystemExit):
            self.stage()

    def test_metadata_sidecar_is_a_configuration(self) -> None:
        sidecar = self.tmp / "tibiametadata.json"
        sidecar.write_text("{}")
        pl.stage_configuration(self.tree, self.tree, None, sidecar)
        self.assertTrue((self.tree / "tibiametadata.json").is_file())

    def test_stock_never_offers_to_delete_cipsoft_data(self) -> None:
        self.assertEqual(pl.data_dir({}, "/"), "")
        self.assertEqual(pl.data_dir(BRAND, "/"), "Demo Org/Demo")
        with self.assertRaises(SystemExit):
            pl.data_dir({"productOrg": "..", "productName": "x"}, "/")

    def test_linux_installer_payload_follows_the_script(self) -> None:
        self.stage()
        out = self.tmp / "demo.run"
        pl.write_linux_installer(self.tree, out)
        lines = out.read_bytes().split(b"\n")
        start = next(line for line in lines if line.startswith(b"tail -n +")).split()[2]
        payload = b"\n".join(lines[int(start) - 1:])
        with tarfile.open(fileobj=io.BytesIO(payload), mode="r:gz") as tar:
            self.assertIn("mods/demo/brand.json", tar.getnames())
        self.assertNotIn(b"@", b"".join(lines[: int(start) - 1]))

    def test_macos_app_can_be_started_after_an_artifact_upload(self) -> None:
        macos = self.tmp / "launcher.app" / "Contents" / "MacOS"
        (macos / "mods").mkdir(parents=True)
        (macos / "launcher").write_bytes(b"binary")
        (macos / "launcher").chmod(0o644)
        pl.restore_executable_bits(self.tmp / "launcher.app")
        self.assertEqual((macos / "launcher").stat().st_mode & 0o777, 0o755)

    def test_ico_png_picks_the_largest(self) -> None:
        def png(size: int) -> bytes:
            return b"\x89PNG\r\n\x1a\n" + struct.pack(">I4sII", 13, b"IHDR", size, size)

        images = [png(16), png(256), png(32)]
        offset, entries = 6 + 16 * len(images), b""
        for image in images:
            entries += struct.pack("<BBBBHHII", 0, 0, 0, 0, 1, 32, len(image), offset)
            offset += len(image)
        ico = self.tmp / "a.ico"
        ico.write_bytes(struct.pack("<HHH", 0, 1, len(images)) + entries + b"".join(images))
        self.assertEqual(pl.ico_png(ico), png(256))


if __name__ == "__main__":
    unittest.main()
