#!/usr/bin/env python3
"""Qt5LegacyControls follows `main` and falls back to the last commit that built."""
from __future__ import annotations

import contextlib
import io
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import legacycontrols as lc  # noqa: E402

CMAKE = Path("client/tibia/legacycontrols/CMakeLists.txt")


class LegacyControlsTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.upstream = Path(tmp.name) / "upstream"
        self.root = Path(tmp.name) / "qtclient"
        (self.root / CMAKE).parent.mkdir(parents=True)
        (self.root / CMAKE).write_text('SOURCES "${LC_CXX_ROOT}/a.cpp"\n')
        (self.root / "third_party").mkdir()
        self.source = self.upstream / lc.SOURCES / "a.cpp"
        self.source.parent.mkdir(parents=True)
        self.git("init", "--quiet")
        self.git("checkout", "--quiet", "-b", "main")
        self.good = self.commit("good")
        (self.root / "third_party/Qt5LegacyControls.pin").write_text(f"# pin\n{self.good}\n")
        self.controls = lc.LegacyControls(self.root, self.upstream.as_uri())

        env = mock.patch.dict(os.environ)
        env.start()
        self.addCleanup(env.stop)
        os.environ.pop("CI", None)
        quiet = contextlib.redirect_stdout(io.StringIO())
        self.output = quiet.__enter__()
        self.addCleanup(quiet.__exit__, None, None, None)

    def git(self, *args):
        env = {k: v for k, v in os.environ.items() if k not in lc.GIT_LOCATION}
        return subprocess.run(
            ["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false", *args],
            cwd=self.upstream, env=env, check=True, capture_output=True, text=True).stdout.strip()

    def commit(self, text):
        self.source.write_text(text)
        self.git("add", "-A")
        self.git("commit", "--quiet", "-m", text)
        return self.git("rev-parse", "HEAD")

    def offline(self):
        self.controls.url = (self.upstream.parent / "missing").as_uri()

    def test_follows_main_and_records_only_on_request(self):
        new = self.commit("new")
        self.assertEqual(self.controls.fetch(), new)
        self.assertEqual(self.controls.pin(), self.good)
        self.controls.hint()
        self.assertIn(f"{lc.REF_ENV}=pinned", self.output.getvalue())
        self.controls.record()
        self.assertEqual(self.controls.pin_file.read_text(), f"# pin\n{new}\n")

    def test_follows_rewritten_main(self):
        self.controls.fetch()
        self.git("checkout", "--quiet", "--orphan", "other")
        self.git("branch", "-D", "main")
        self.git("branch", "-m", "main")
        rewritten = self.commit("rewritten")
        self.assertEqual(self.controls.fetch(), rewritten)

    def test_ci_keeps_the_pin(self):
        self.commit("new")
        self.controls.fetch()
        os.environ["CI"] = "true"
        self.controls.record()
        self.assertEqual(self.controls.pin(), self.good)

    def test_unusable_main_falls_back(self):
        self.git("rm", "--quiet", "-r", lc.SOURCES)
        self.git("commit", "--quiet", "-m", "moved")
        self.assertEqual(self.controls.fetch(), self.good)
        self.assertEqual(self.controls.from_main(), "")

    def test_offline_falls_back_to_kept_pin(self):
        self.commit("new")
        self.controls.fetch()
        self.offline()
        self.assertEqual(self.controls.fetch(), self.good)

    def test_offline_without_checkout_fails(self):
        self.offline()
        with self.assertRaises(lc.Error):
            self.controls.fetch()

    def test_forced_pin_is_not_recorded(self):
        new = self.commit("new")
        self.assertEqual(self.controls.fetch("pinned"), self.good)
        self.assertEqual(self.controls.fetch(new), new)
        self.assertEqual(self.controls.fetch(fetched=True), new)
        self.controls.record()
        self.assertEqual(self.controls.pin(), self.good)

    def test_rejects_unknown_ref_and_local_changes(self):
        with self.assertRaises(lc.Error):
            self.controls.fetch("develop")
        self.controls.fetch()
        (self.controls.checkout / lc.SOURCES / "a.cpp").write_text("edited")
        with self.assertRaises(lc.Error):
            self.controls.fetch()

    def test_repository_pin_and_sources_are_readable(self):
        controls = lc.LegacyControls(Path(lc.__file__).resolve().parents[2])
        self.assertRegex(controls.pin(), lc.SHA)


if __name__ == "__main__":
    unittest.main()
