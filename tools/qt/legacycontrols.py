#!/usr/bin/env python3
"""Fetch the C++ of QtQuick.LegacyControls from CipSoft-Tibia/Qt5LegacyControls.

  legacycontrols.py fetch   check out the latest `main` in third_party/Qt5LegacyControls
  legacycontrols.py record  after a successful build: store that commit as the pin
  legacycontrols.py hint    after a failed build: say how to go back to the pin

third_party/Qt5LegacyControls.pin holds the last commit that built. `fetch` falls
back to it when `main` cannot be fetched or lacks a file the build compiles.

QTCLIENT_LEGACYCONTROLS_REF=main (default) | pinned | <full commit sha>
QTCLIENT_LEGACYCONTROLS_FETCHED=1  this build already fetched; keep the checkout
"""

from __future__ import annotations

import os
import re
import subprocess
import sys
from pathlib import Path

URL = "https://github.com/CipSoft-Tibia/Qt5LegacyControls.git"
BRANCH = "refs/heads/main"
SOURCES = "QtQuick/LegacyControls"
REF_ENV = "QTCLIENT_LEGACYCONTROLS_REF"
FETCHED_ENV = "QTCLIENT_LEGACYCONTROLS_FETCHED"
SHA = re.compile(r"[0-9a-f]{40}")
TIMEOUT = 30
# Set by git hooks; they would point git at the qtclient repository.
GIT_LOCATION = ("GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR",
                "GIT_OBJECT_DIRECTORY", "GIT_ALTERNATE_OBJECT_DIRECTORIES", "GIT_PREFIX")


class Error(Exception):
    pass


def log(message: str) -> None:
    print(f"[legacycontrols] {message}", flush=True)


class LegacyControls:
    def __init__(self, root: Path, url: str = URL):
        self.root = root
        self.url = url
        self.checkout = root / "third_party/Qt5LegacyControls"
        self.pin_file = root / "third_party/Qt5LegacyControls.pin"
        cmake = (root / "client/tibia/legacycontrols/CMakeLists.txt").read_text(encoding="utf-8")
        self.required = re.findall(r'"\$\{LC_CXX_ROOT\}/([^"]+)"', cmake)
        if not self.required:
            raise Error("client/tibia/legacycontrols/CMakeLists.txt lists no sources")

    def git(self, *args: str) -> str:
        env = {k: v for k, v in os.environ.items() if k not in GIT_LOCATION}
        env["GIT_TERMINAL_PROMPT"] = "0"
        env["GCM_INTERACTIVE"] = "never"
        try:
            done = subprocess.run(
                ["git", "-c", "advice.detachedHead=false", *args], cwd=self.checkout, env=env,
                stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=TIMEOUT)
        except subprocess.TimeoutExpired:
            raise Error(f"git {args[0]} timed out after {TIMEOUT}s") from None
        except OSError as exc:
            raise Error(f"cannot run git: {exc}") from None
        if done.returncode:
            raise Error(f"git {args[0]} failed: {done.stderr.strip() or done.returncode}")
        return done.stdout.strip()

    def pin(self) -> str:
        for line in self.pin_file.read_text(encoding="utf-8").splitlines():
            line = line.strip()
            if line and not line.startswith("#"):
                if SHA.fullmatch(line):
                    return line
                break
        raise Error(f"{self.pin_file} holds no commit sha")

    def ensure_repo(self) -> None:
        if not (self.checkout / ".git").exists():
            if self.checkout.exists() and any(self.checkout.iterdir()):
                raise Error(f"{self.checkout} is not a git checkout; remove it")
            self.checkout.mkdir(parents=True, exist_ok=True)
            self.git("init", "--quiet")
        if Path(self.git("rev-parse", "--show-toplevel")).resolve() != self.checkout.resolve():
            raise Error(f"{self.checkout} is not a git checkout; remove it")

    def head(self) -> str:
        if not (self.checkout / ".git").exists():
            return ""
        try:
            return self.git("rev-parse", "--verify", "--quiet", "HEAD")
        except Error:
            return ""

    def marker(self) -> Path:
        """Holds the checked-out commit when it came from `main`."""
        return self.checkout / self.git("rev-parse", "--git-path", "qtclient-from-main")

    def from_main(self) -> str:
        head = self.head()
        if not head:
            return ""
        marker = self.marker()
        return head if marker.is_file() and marker.read_text().strip() == head else ""

    def usable(self, sha: str) -> bool:
        try:
            names = self.git("ls-tree", "--name-only", sha, f"{SOURCES}/").splitlines()
        except Error:
            return False
        return all(f"{SOURCES}/{name}" in names for name in self.required)

    def obtain(self, sha: str, ref: str) -> str:
        """Make `sha` available locally and check that the build can use it."""
        try:
            self.git("cat-file", "-e", f"{sha}^{{commit}}")
        except Error:
            self.git("fetch", "--quiet", "--no-tags", "--depth=1", self.url, ref)
            sha = self.git("rev-parse", "FETCH_HEAD^{commit}")
        if not self.usable(sha):
            raise Error(f"{sha[:12]} lacks C++ files that client/tibia/legacycontrols/CMakeLists.txt lists")
        return sha

    def latest(self) -> str:
        out = self.git("ls-remote", "--exit-code", self.url, BRANCH)
        return self.obtain(out.split()[0], BRANCH)

    def pinned(self, sha: str) -> str:
        return self.obtain(sha, sha)

    def switch(self, sha: str, from_main: bool) -> None:
        if sha != self.head():
            self.git("checkout", "--quiet", "--detach", sha)
        marker = self.marker()
        if from_main:
            marker.write_text(sha)
        elif marker.exists():
            marker.unlink()

    def fetch(self, ref: str = "main", fetched: bool = False) -> str:
        ref = ref or "main"
        if ref not in ("main", "pinned") and not SHA.fullmatch(ref):
            raise Error(f"{REF_ENV}={ref}: use main, pinned or a full commit sha")
        pin = self.pin()
        self.ensure_repo()
        current = self.head()
        if current and self.git("status", "--porcelain", "--untracked-files=no"):
            raise Error(f"{self.checkout} has local changes; discard them or move them elsewhere")
        if fetched and current and self.usable(current):
            return current

        if ref != "main":
            sha = self.pinned(pin if ref == "pinned" else ref)
            self.switch(sha, from_main=False)
            log(f"using {sha[:12]} ({REF_ENV}={ref})")
            return sha

        try:
            sha = self.latest()
        except Error as exc:
            log(f"warning: no usable main: {exc}")
            try:
                sha = self.pinned(pin)
                log(f"using the pinned commit {sha[:12]}")
            except Error as pin_exc:
                if not (current and self.usable(current)):
                    raise Error(f"cannot get the pinned commit {pin}: {pin_exc}") from None
                sha = current
                log(f"warning: pinned commit {pin[:12]} unavailable; keeping local {sha[:12]}")
            self.switch(sha, from_main=False)
            return sha

        try:  # keep the fallback at hand while offline
            self.git("update-ref", "refs/qtclient/pinned", self.pinned(pin))
        except Error as exc:
            log(f"warning: pinned commit {pin[:12]} unavailable: {exc}")
        self.switch(sha, from_main=True)
        note = "" if sha == pin else f" (pinned: {pin[:12]})"
        log(f"using main at {sha[:12]}{note}")
        return sha

    def record(self) -> None:
        sha = self.from_main()
        pin = self.pin()
        if not sha or sha == pin:
            return
        if os.environ.get("CI"):
            log(f"built with main at {sha}; the pinned commit is {pin}")
            return
        text = self.pin_file.read_text(encoding="utf-8").replace(pin, sha)
        with open(self.pin_file, "w", encoding="utf-8", newline="\n") as out:
            out.write(text)
        self.git("update-ref", "refs/qtclient/pinned", sha)
        log(f"pin moved {pin[:12]} -> {sha[:12]}; commit third_party/Qt5LegacyControls.pin")

    def hint(self) -> None:
        sha = self.from_main()
        pin = self.pin()
        if sha and sha != pin:
            log(f"this build used main at {sha[:12]}. If that broke it, rebuild with "
                f"{REF_ENV}=pinned to use {pin[:12]}")


def main(argv: list[str]) -> int:
    if len(argv) != 1 or argv[0] not in ("fetch", "record", "hint"):
        print(__doc__, file=sys.stderr)
        return 2
    try:
        controls = LegacyControls(Path(__file__).resolve().parents[2])
        if argv[0] == "fetch":
            controls.fetch(os.environ.get(REF_ENV, ""), bool(os.environ.get(FETCHED_ENV)))
        elif argv[0] == "record":
            controls.record()
        else:
            controls.hint()
    except (Error, OSError) as exc:
        print(f"[legacycontrols] {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
