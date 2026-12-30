#!/usr/bin/env python3
"""Fail when a file uses a word GLOSSARY.md replaced (tip, pack, stock, host for qtclient).

Only the replaced meaning is an error: a network host, a zip pack or an item stock
stays. ALLOWED lists those lines; add to it only for a real other meaning.
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# History, the glossary itself, third-party code and CipSoft files.
SKIP = re.compile(
    r"^(CHANGELOG\.md|GLOSSARY\.md|scripts/ci/check-vocabulary\.py|data/)"
    r"|(^|/)(third_party|vendor)/|\.(png|ico|icns|jpg|ogg|webp|ttf|otf|cam|dat|bin|gz|json)$"
)

WORDS = re.compile(
    r"(?<![\w-])(?:[Tt]ips?|TIP|[Ss]tock|kind-A|[Pp]acks?)(?![\w-])"
    r"|\bpack-(?:owned|side|facing|filled|defined)\b"
    r"|(?:^|[^\w])Host(?: \([^)]*\))?: |\b[Hh]ost (?:API|ABI|concern|shim|extension)\b|\bhost-(?:pushed|opaque)\b"
    r"|\bBare Dist\b|\bDist\b",
    re.M,
)
NAMES = re.compile(
    r"\bQTCLIENT_(?:PACKS?|DEV_PACK_\w+|HOST_\w+|GAMEHOST_\w+)\b|\bQtClient(?:Host|PackHost|GameHost)\w*"
    r"|\bhost(?:BuildId|_build_id|_api_v1)\b|\bpack_host\w*|\bgame_?host\w*|\bSTOCK_HOST\b|\bPRODUCT=1\b"
)

ALLOWED = [
    # zip packs of a release's files (a published file format)
    ("tools/publish/content_store.py", r""),
    ("tools/publish/package_desktop.py", r"zip packs|/packs/"),
    # "to pack": a verb, or struct.pack
    ("", r"struct\.pack|\b[Pp]acks (?:it|a tile id|the arg|\"0xA|\+0x)"),
    # marker files and cache keys other repositories share
    ("", r"\.pack\.stamp|ccache-pack|\(client \| pack \| qt\)|pack cuts|/ pack-wasm"),
    # item stock
    ("", r"(?i)stash|largest.?stock|npc_trade_currency"),
    # Qt's ready-made shader files
    ("client/tibia/main.cpp", r"100-es-only pack"),
    # the message for removed option names
    ("cmake/TibiaMods.cmake", r"foreach\(_gone "),
    # an HTTP header
    ("shared/src/downloadpool.cpp", r"\"Host\""),
    ("tools/emscripten-web-serve.py", r""),
]


def allowed(path: str, line: str) -> bool:
    return any((not p or p == path) and re.search(rx, line) for p, rx in ALLOWED)


def main() -> int:
    files = subprocess.run(
        ["git", "-C", str(ROOT), "ls-files", "-co", "--exclude-standard"],
        check=True, capture_output=True, text=True,
    ).stdout.splitlines()
    bad: list[str] = []
    for rel in files:
        path = ROOT / rel
        if SKIP.search(rel) or not path.is_file():
            continue
        try:
            text = path.read_text(encoding="utf-8")
        except UnicodeDecodeError:
            continue
        if not (WORDS.search(text) or NAMES.search(text)):
            continue
        for number, line in enumerate(text.splitlines(), 1):
            hit = WORDS.search(line) or NAMES.search(line)
            if hit and not allowed(rel, line):
                bad.append(f"{rel}:{number}: \"{hit.group(0).strip()}\" in: {line.strip()[:110]}")
    if bad:
        print("check-vocabulary: words GLOSSARY.md replaced:", file=sys.stderr)
        for entry in bad[:60]:
            print(f"  {entry}", file=sys.stderr)
        if len(bad) > 60:
            print(f"  …and {len(bad) - 60} more", file=sys.stderr)
        return 1
    print(f"check-vocabulary: ok ({len(files)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
