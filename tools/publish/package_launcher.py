#!/usr/bin/env python3
"""Stage the Qt CIP launcher with its runtime and write its installer.

Output (under --out):
  installers/<platform>/          staged tree (QtClient.app / qtclient.exe+DLLs / qtclient-launcher)
  installers/windows-x64.exe      per-user NSIS installer (installer/windows.nsi, needs makensis)
  installers/linux-x64.run        self-extracting per-user installer (installer/linux-install.sh)
  installers/macos-arm64.dmg      disk image (drag to Applications) + .zip for assemble fallbacks

The binary is CipSoft's launcher: what a Mod changes is read next to it at
runtime. --mods stages what it reads of the build's mods/ (brand.json with the CDN,
launcher.json, mod.json, launcher images); --metadata stages a tibiametadata.json
sidecar (demo). With neither, the launcher has no configuration url and answers
"currently down for maintenance", so staging fails.

Python zipfile follows symlinks and drops directory links, which destroys Qt
framework layout inside QtClient.app and makes Gatekeeper report the app as
"damaged". macOS packaging uses ditto + hdiutil so symlinks stay intact.
"""
from __future__ import annotations

import argparse
import gzip
import io
import json
import re
import shutil
import struct
import subprocess
import sys
import tarfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from package_desktop import (  # noqa: E402
    APP_NAME,
    BUNDLE_ID,
    MACOS_BUNDLE_RPATH,
    OTC,
    PLATFORMS,
    brand_icns,
    brand_resource,
    cip_client_version,
    copy_msvc_runtime,
    ldd_qt_libs,
    macos_bundle_rpaths,
    macos_check_binary,
    qt_prefix,
    require_xcb,
    set_rpath,
    without_qt_sqldrivers,
)

LAUNCHER_BUILD = {
    "macos-arm64": "launcher.app",
    "windows-x64": "launcher.exe",
    "linux-x64": "launcher",
}
# Widgets + Network plugins the launcher may load.
LINUX_LAUNCHER_PLUGINS = (
    "platforms",
    "xcbglintegrations",
    "imageformats",
    "iconengines",
    "tls",
    "networkinformation",
    "styles",
)
HERE = Path(__file__).resolve().parent
TEMPLATES = HERE / "installer"
# What the launcher reads of a Mod (brand.cpp, launcherfilesystemhelper.cpp).
LAUNCHER_MOD_FILES = ("brand.json", "launcher.json", "mod.json")


def linux_executable() -> str:
    """CIP package.json executable: <brand>-launcher (with a branded Mod) / qtclient-launcher (bare)."""
    return f"{APP_NAME.lower()}-launcher"


def stage_configuration(app_dir: Path, sidecar_dir: Path, mods: Path | None, metadata: Path | None) -> None:
    """Give the launcher its brand and configuration url (see the module docstring)."""
    configured = False
    for mod in sorted(p for p in mods.iterdir() if p.is_dir()) if mods else ():
        dest = app_dir / "mods" / mod.name
        for name in LAUNCHER_MOD_FILES:
            if (mod / name).is_file():
                dest.mkdir(parents=True, exist_ok=True)
                shutil.copy2(mod / name, dest / name)
        if (mod / "images" / "launcher").is_dir():
            shutil.copytree(mod / "images" / "launcher", dest / "images" / "launcher", dirs_exist_ok=True)
        if (mod / "brand.json").is_file():
            configured |= bool(json.loads((mod / "brand.json").read_text(encoding="utf-8")).get("defaultCdn"))
    if metadata:
        sidecar_dir.mkdir(parents=True, exist_ok=True)
        shutil.copy2(metadata, sidecar_dir / "tibiametadata.json")
        configured = True
    if not configured:
        raise SystemExit(
            "[launcher] no configuration url: pass --mods with a branded Mod (brand.json defaultCdn) "
            "or --metadata — the launcher would only say it is down for maintenance"
        )


def staged_brand(app_dir: Path) -> dict:
    """brand.json of the first branded Mod, as LauncherBrand::load picks it; {} for a bare build."""
    path = next(iter(sorted(app_dir.glob("mods/*/brand.json"))), None)
    return json.loads(path.read_text(encoding="utf-8")) if path else {}


def data_dir(brand: dict, sep: str) -> str:
    """<org><sep><product> of the launcher's data directory; empty for a bare build, whose
    directory is CipSoft's own and must survive an uninstall."""
    org, product = brand.get("productOrg") or "", brand.get("productName") or ""
    if not org or not product:
        return ""
    for value in (org, product):
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9 _.-]*", value):
            raise SystemExit(f"[launcher] brand name {value!r} cannot name a directory")
    return f"{org}{sep}{product}"


def find_launcher(bin_dir: Path, platform: str) -> Path:
    """qtclient launcher at <bin>/launcher[.app|/exe] (TOGGLE_BIN_FOLDER=ON)."""
    name = LAUNCHER_BUILD[platform]
    path = bin_dir / name
    want_dir = name.endswith(".app")
    if path.exists() and (path.is_dir() if want_dir else path.is_file()):
        return path
    raise SystemExit(
        f"[launcher] missing {path} (build: scripts/lifecycle/build/entrypoint.sh --launcher)"
    )


def brand_launcher_macos(app: Path) -> Path:
    """Rename launcher.app → APP_NAME.app (Mod brand via QTCLIENT_APP_NAME)."""
    target = app.parent / f"{APP_NAME}.app"
    if app != target:
        shutil.rmtree(target, ignore_errors=True)
        app.rename(target)
        app = target
    contents = app / "Contents"
    plist_path = contents / "Info.plist"
    import plistlib

    with open(plist_path, "rb") as fh:
        plist = plistlib.load(fh)
    old_exe = plist.get("CFBundleExecutable", "launcher")
    macos = contents / "MacOS"
    if old_exe != APP_NAME and (macos / old_exe).is_file():
        (macos / old_exe).rename(macos / APP_NAME)
    plist.update(
        CFBundleExecutable=APP_NAME,
        CFBundleName=APP_NAME,
        CFBundleDisplayName=APP_NAME,
        CFBundleIdentifier=BUNDLE_ID,
        CFBundleIconFile=APP_NAME,
    )
    with open(plist_path, "wb") as fh:
        plistlib.dump(plist, fh)
    resources = contents / "Resources"
    resources.mkdir(parents=True, exist_ok=True)
    icns = brand_icns()
    if icns is not None:
        shutil.copy2(icns, resources / f"{APP_NAME}.icns")
    return app


def adhoc_sign_macos(app: Path) -> None:
    subprocess.run(["xattr", "-cr", str(app)], check=False)
    subprocess.run(
        ["codesign", "--force", "--deep", "--sign", "-", str(app)],
        check=True,
    )


def restore_executable_bits(app: Path) -> None:
    """GitHub artifacts drop file modes: without this the app cannot be started."""
    for path in (app / "Contents" / "MacOS").iterdir():
        if path.is_file():
            path.chmod(0o755)


def stage_macos(build: Path, dest: Path, qt: Path, mods: Path | None, metadata: Path | None) -> Path:
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    staged = dest / build.name
    subprocess.run(["ditto", str(build), str(staged)], check=True)
    restore_executable_bits(staged)
    deploy = [
        str(qt / "bin" / "macdeployqt"),
        str(staged),
        "-always-overwrite",
        "-verbose=1",
        "-appstore-compliant",
    ]
    with without_qt_sqldrivers(qt):
        subprocess.run(deploy, check=True)
    shutil.rmtree(staged / "Contents" / "PlugIns" / "sqldrivers", ignore_errors=True)
    app = brand_launcher_macos(staged)
    executable = app / "Contents" / "MacOS" / APP_NAME
    macos_bundle_rpaths(executable, MACOS_BUNDLE_RPATH)
    macos_check_binary(executable)
    stage_configuration(app / "Contents" / "MacOS", app / "Contents" / "Resources", mods, metadata)
    # Ad-hoc so the local tree is sealed; CI re-signs with Developer ID when secrets exist.
    adhoc_sign_macos(app)
    return app


def stage_windows(build: Path, dest: Path, qt: Path, mods: Path | None, metadata: Path | None) -> Path:
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    exe = dest / f"{APP_NAME}.exe"
    shutil.copy2(build, exe)
    for dll in build.parent.glob("*.dll"):
        shutil.copy2(dll, dest / dll.name)
    deploy = [
        str(qt / "bin" / "windeployqt.exe"),
        "--release",
        "--no-translations",
        "--no-compiler-runtime",
        "--no-system-d3d-compiler",
        "--no-opengl-sw",
        "--no-quick",
        "--no-quick-import",
        "--dir",
        str(dest),
        str(exe),
    ]
    subprocess.run(deploy, check=True)
    copy_msvc_runtime(dest)
    icon = brand_resource("ico")
    if icon is not None:
        shutil.copy2(icon, dest / f"{APP_NAME}.ico")
    stage_configuration(dest, dest, mods, metadata)
    return dest


def stage_linux(build: Path, dest: Path, qt: Path, mods: Path | None, metadata: Path | None) -> Path:
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    require_xcb(qt)
    binary = dest / linux_executable()
    shutil.copy2(build, binary)
    binary.chmod(0o755)

    elves = [binary]
    for category in LINUX_LAUNCHER_PLUGINS:
        src = qt / "plugins" / category
        if src.is_dir():
            shutil.copytree(src, dest / "plugins" / category, symlinks=False)
            elves += sorted((dest / "plugins" / category).glob("*.so"))

    libs: dict[str, Path] = {}
    for elf in elves:
        libs.update(ldd_qt_libs(elf, qt / "lib"))
    (dest / "lib").mkdir()
    for name, src in sorted(libs.items()):
        shutil.copy2(src.resolve(), dest / "lib" / name)
    (dest / "qt.conf").write_text(
        "[Paths]\nPrefix = .\nLibraries = lib\nPlugins = plugins\n"
    )

    set_rpath(binary, "$ORIGIN/lib")
    for lib in (dest / "lib").iterdir():
        set_rpath(lib, "$ORIGIN")
    for elf in elves[1:]:
        depth = len(elf.relative_to(dest).parts) - 1
        set_rpath(elf, "$ORIGIN/" + "/".join([".."] * depth) + "/lib")
    icon = brand_resource("ico")
    if icon is not None:
        (dest / f"{APP_NAME.lower()}.png").write_bytes(ico_png(icon))
    stage_configuration(dest, dest, mods, metadata)
    (dest / "uninstall.sh").write_text(linux_template("linux-uninstall.sh", staged_brand(dest)), encoding="utf-8")
    return dest


def ico_png(ico: Path) -> bytes:
    """The largest PNG image of an .ico (Linux desktop entries cannot show .ico)."""
    data = ico.read_bytes()
    count = struct.unpack_from("<HHH", data)[2]
    images = [struct.unpack_from("<II", data, 6 + 16 * i + 8) for i in range(count)]
    pngs = [data[offset:offset + size] for size, offset in images if data[offset:offset + 4] == b"\x89PNG"]
    if not pngs:
        raise SystemExit(f"[launcher] {ico} has no PNG image")
    return max(pngs, key=lambda png: struct.unpack_from(">I", png, 16)[0])


def linux_template(name: str, brand: dict, **extra: str) -> str:
    text = (TEMPLATES / name).read_text(encoding="utf-8")
    values = {
        "APP": APP_NAME,
        "ID": APP_NAME.lower(),
        "VERSION": cip_client_version(),
        "EXECUTABLE": linux_executable(),
        "ICON": f"{APP_NAME.lower()}.png",
        "DATA_DIR": data_dir(brand, "/"),
        **extra,
    }
    for key, value in values.items():
        text = text.replace(f"@{key}@", value)
    return text


def write_linux_installer(tree: Path, path: Path) -> None:
    """The install script followed by the tree as .tar.gz."""
    script = linux_template("linux-install.sh", staged_brand(tree))
    script = script.replace("@PAYLOAD_LINE@", str(script.count("\n") + 1))

    def entry(info: tarfile.TarInfo) -> tarfile.TarInfo:
        info.uid = info.gid = 0
        info.uname = info.gname = ""
        return info

    payload = io.BytesIO()
    with gzip.GzipFile(fileobj=payload, mode="wb", mtime=0) as gz, tarfile.open(fileobj=gz, mode="w") as tar:
        for child in sorted(tree.iterdir()):
            tar.add(child, child.name, filter=entry)
    path.write_bytes(script.encode() + payload.getvalue())
    path.chmod(0o755)


def find_makensis() -> str:
    default = Path("C:/Program Files (x86)/NSIS/makensis.exe")
    makensis = shutil.which("makensis") or (str(default) if default.is_file() else None)
    if makensis is None:
        raise SystemExit("[launcher] the Windows installer needs NSIS (choco install nsis / brew install makensis)")
    return makensis


def write_windows_installer(tree: Path, path: Path) -> None:
    brand = staged_brand(tree)
    size = sum(p.stat().st_size for p in tree.rglob("*") if p.is_file())
    defines = {
        "APP": APP_NAME,
        "VERSION": cip_client_version(),
        "PUBLISHER": brand.get("productOrg") or APP_NAME,
        "SRC": str(tree),
        "SEP": "\\" if sys.platform == "win32" else "/",
        "OUT": str(path),
        "SIZE_KB": str(size // 1024),
    }
    if brand.get("productUrl"):
        defines["URL"] = brand["productUrl"]
    if data_dir(brand, "\\"):
        defines["DATA_DIR"] = data_dir(brand, "\\")
    icon = tree / f"{APP_NAME}.ico"
    if icon.is_file():
        defines.update(ICON=str(icon), SHORTCUT_ICON=icon.name)
    path.unlink(missing_ok=True)
    subprocess.run(
        [find_makensis(), "-V2", *(f"-D{k}={v}" for k, v in defines.items()), str(TEMPLATES / "windows.nsi")],
        check=True,
    )


def write_macos_dmg(app: Path, dmg_path: Path) -> None:
    """Create a UDZO DMG that preserves .app framework symlinks."""
    dmg_path.parent.mkdir(parents=True, exist_ok=True)
    dmg_path.unlink(missing_ok=True)
    # Also keep a symlink-preserving zip next to the DMG for assemble fallbacks.
    zip_path = dmg_path.with_suffix(".zip")
    zip_path.unlink(missing_ok=True)
    subprocess.run(
        ["ditto", "-c", "-k", "--keepParent", str(app), str(zip_path)],
        check=True,
    )
    # Stage a clean folder so the DMG root is QtClient.app (drag-to-Applications).
    stage = dmg_path.parent / f".dmg-stage-{app.stem}"
    shutil.rmtree(stage, ignore_errors=True)
    stage.mkdir(parents=True)
    subprocess.run(["ditto", str(app), str(stage / app.name)], check=True)
    # Applications symlink for the usual drag-install UX.
    applications = stage / "Applications"
    if applications.exists() or applications.is_symlink():
        applications.unlink()
    applications.symlink_to("/Applications")
    subprocess.run(
        [
            "hdiutil",
            "create",
            "-volname",
            APP_NAME,
            "-srcfolder",
            str(stage),
            "-ov",
            "-format",
            "UDZO",
            str(dmg_path),
        ],
        check=True,
    )
    shutil.rmtree(stage, ignore_errors=True)


def stage_launcher(platform: str, bin_dir: Path, dest: Path, mods: Path | None, metadata: Path | None) -> Path:
    build, qt = find_launcher(bin_dir, platform), qt_prefix()
    stage = {"macos-arm64": stage_macos, "windows-x64": stage_windows, "linux-x64": stage_linux}[platform]
    return stage(build, dest, qt, mods, metadata)


def write_installer(platform: str, staged: Path, installers: Path) -> Path:
    suffix, write = {
        "macos-arm64": ("dmg", write_macos_dmg),
        "windows-x64": ("exe", write_windows_installer),
        "linux-x64": ("run", write_linux_installer),
    }[platform]
    path = installers / f"{platform}.{suffix}"
    write(staged, path)
    return path


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--platform", choices=PLATFORMS, required=True)
    ap.add_argument("--bin", type=Path, help="cmake build dir holding the launcher binary")
    ap.add_argument("--out", type=Path, required=True, help="desktop slice root (installers/ written here)")
    ap.add_argument("--mods", type=Path, help="the build's mods/ dir: brand and launcher settings of its Mods")
    ap.add_argument("--metadata", type=Path, help="tibiametadata.json to ship next to the launcher")
    ap.add_argument("--installer-only", action="store_true",
                    help="write the installer from the tree staged before (e.g. after signing its executable)")
    args = ap.parse_args()

    installers = args.out.resolve() / "installers"
    staged = installers / args.platform
    if args.installer_only:
        if args.platform == "macos-arm64":
            staged = staged / f"{APP_NAME}.app"
        if not staged.is_dir():
            ap.error(f"--installer-only: nothing staged at {staged}")
    else:
        if args.bin is None:
            ap.error("--bin is required")
        staged = stage_launcher(args.platform, args.bin.resolve(), staged, args.mods, args.metadata)
    path = write_installer(args.platform, staged, installers)
    print(f"[launcher] {args.platform} -> {staged} + {path} ({path.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
