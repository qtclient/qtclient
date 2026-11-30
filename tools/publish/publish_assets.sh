#!/usr/bin/env bash
# Publish the CIP-derived slice of the CDN bundle (see qtclient/release).
#
# Slice layout (bundle-relative; manifests never hold absolute URLs):
#   .qtclient/v3/content-things.json — CIP-flat file list
#                                    (Contents/Resources/assets/… + fonts),
#                                    added to the web + desktop targets by assemble.py
#   content/<aa>/<sha256>          — its blobs; packs/<aa>/<sha256>.zip — its zip packs
#   images/store/                  — CIP store icons (coinImagesURL), from
#                                    $QTCAAC_STORE_IMAGES (not shipped here)
#   images/payment/                — webshop product art (optional placeholders)
#   assets/store/                  — legacy alias (copied from images/store for old tips)
#   assets/{outfits,items}/manifest.json — {"revision", "path": "<rev>/"} (portal)
#   assets/outfits/<rev>/<looktype>/     — outfit frames (tools/publish/aac/outfits.py)
#   assets/items/<rev>/<client id>.png   — item sprites + names.json (tools/publish/aac/items.py)
#   .qtclient/assets.json            — pointer read by the bundle build
#
# Assets, outfits and items come from `make extract` on a machine with Tibia,
# so CI never builds this slice; --push uploads it as the files-only image
# ghcr.io/qtclient/cdn-assets.
#
# Usage:
#   python3 apps/qtclient/tools/publish/cli.py assets              # local → TIBIA_ASSETS_SLICE
#   python3 apps/qtclient/tools/publish/cli.py assets --push       # + push ghcr cdn-assets
#   python3 apps/qtclient/tools/publish/cli.py assets things       # one part (things|store|outfits|items)
#
# Env:
#   TIBIA_ASSETS_SLICE    local output, default ./dist/slices/assets
#   TIBIA_ASSETS_IMAGE    default ghcr.io/qtclient/cdn-assets (needs `docker login ghcr.io`)
#   CLIENT_VERSION         protocol stamp for .qtclient metadata (default 1533)
#   QTCAAC_STORE_IMAGES   store icon tree ({13,32,64,home}/…); required for `store`
#   QTCAAC_PAYMENT_IMAGES optional webshop art tree
#   QTCLIENT_AAC_DIR      rendered items/outfits, default <qtclient>/data/aac
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
OTC="$(cd "$SCRIPT_DIR/../.." && pwd)"
if [[ "$(basename "$(dirname "$OTC")")" == "apps" ]]; then
  ROOT="$(cd "$OTC/../.." && pwd)"
else
  ROOT="$(cd "$OTC/.." && pwd)"
fi
cd "$ROOT"

VERSION="${CLIENT_VERSION:-1533}"
SLICE="${TIBIA_ASSETS_SLICE:-$ROOT/dist/slices/assets}"
IMAGE="${TIBIA_ASSETS_IMAGE:-ghcr.io/qtclient/cdn-assets}"
PUSH=0
ONLY=""

for arg in "$@"; do
  case "$arg" in
    --push) PUSH=1 ;;
    things|store|outfits|items) ONLY="$arg" ;;
    -h|--help)
      sed -n '2,27p' "$0"
      exit 0
      ;;
    *)
      echo "unknown arg: $arg" >&2
      exit 1
      ;;
  esac
done

publish_things() {
  local src="$OTC/data/assets"
  if [[ ! -f "$src/catalog-content.json" ]]; then
    echo "[assets] missing $src/catalog-content.json — run: make extract" >&2
    exit 1
  fi
  if [[ ! -f "$src/graphics_resources.rcc" ]]; then
    echo "[assets] missing graphics_resources.rcc — run: make extract / tibia-sync" >&2
    exit 1
  fi
  # CipSoft minimap: CIP Resources/minimap/ tiles (copied by make extract). Optional
  # tibiamaps minimap.otmm is legacy (`make extract … EXTRACT_FLAGS=--otmm`).
  if [[ ! -d "$src/minimap" && ! -f "$src/minimap.otmm" ]]; then
    echo "[assets] WARN: no CIP minimap/ (or minimap.otmm) under $src — CipSoft starts with an empty map" >&2
  fi

  # The map's satellite-/minimap-*.bmp.lzma chunks ship as in CipSoft's install
  # (Resources/assets): they are not catalog assets, but map.dat names every one
  # and the Cyclopedia map requests them; a missing one is the same "Update
  # failed. Please reinstall" error as a missing catalog file.
  # Every catalog file ships (CipSoft's asset manager loads all of them; a missing
  # one is a broken install: "Update failed. Please reinstall"), including the
  # fullmap backdrop. Only the catalog's appearances ship (older ones linger after
  # an extract).
  local appearances
  appearances="$(python3 -c 'import json,sys; print(next(e["file"] for e in json.load(open(sys.argv[1])) if e.get("type") == "appearances"))' \
    "$src/catalog-content.json")"
  local tree assets_dir
  tree="$(mktemp -d "${TMPDIR:-/tmp}/qtclient-assets.XXXXXX")"
  # CIP install paths under the package root (launcher installAssets).
  assets_dir="$tree/Contents/Resources/assets"
  mkdir -p "$assets_dir" "$tree/Contents/MacOS"
  cleanup_tree() { rm -rf "$tree"; }
  trap cleanup_tree RETURN
  # CipSoft: Resources/minimap is a sibling of Resources/assets (not nested under assets).
  rsync -a --delete \
    --exclude 'sounds' --exclude 'graphics_resources.rcc' \
    --exclude 'minimap' --exclude 'minimap.otmm' \
    --include "$appearances" --exclude 'appearances-*' "$src/" "$assets_dir/"

  # Every catalog file must be in the package (CipSoft's asset manager fails the
  # install otherwise — browser shows "Update failed. Please reinstall"). The
  # fullmap backdrop is the one that most often drifts after a CipSoft extract.
  python3 - "$src/catalog-content.json" "$assets_dir" <<'PY'
import json, sys
from pathlib import Path
catalog, root = sys.argv[1], Path(sys.argv[2])
entries = json.load(open(catalog))
missing = [e["file"] for e in entries if not (root / e["file"]).is_file()]
if missing:
    sys.exit(f"[assets] catalog files missing from the package: {missing[:5]} (+{max(0, len(missing) - 5)})")
fullmap = [e["file"] for e in entries if e.get("type") == "fullmap"]
if not fullmap:
    sys.exit("[assets] catalog-content.json has no type=fullmap backdrop")
print(f"[assets] fullmap backdrop ok: {fullmap[0]}")
PY

  # Engine UI art — CIP ships this in the client package; keep it on the assets
  # tip too so WASM/desktop Play has chrome before the engine slice is complete.
  cp "$src/graphics_resources.rcc" "$tree/Contents/MacOS/graphics_resources.rcc"

  if [[ -d "$src/minimap" ]]; then
    mkdir -p "$tree/Contents/Resources/minimap"
    rsync -a --delete "$src/minimap/" "$tree/Contents/Resources/minimap/"
    echo "[assets] CipSoft minimap → Contents/Resources/minimap"
  fi
  if [[ -f "$src/minimap.otmm" ]]; then
    mkdir -p "$tree/Contents/Resources/minimap"
    cp "$src/minimap.otmm" "$tree/Contents/Resources/minimap/minimap.otmm"
  fi

  # Prefer CIP-flat assets/spells.json from extract; fall back to game-tables carve.
  local tables="$OTC/data/assets/game-tables/spells.json"
  if [[ -f "$assets_dir/spells.json" ]]; then
    :
  elif [[ -f "$src/spells.json" ]]; then
    cp "$src/spells.json" "$assets_dir/spells.json"
  elif [[ -f "$tables" ]]; then
    cp "$tables" "$assets_dir/spells.json"
  else
    echo "[assets] WARN: no spells.json (make extract); the spell list stays empty" >&2
  fi
  # Magical Archive previews (CIP :/spells/spells-previews.json).
  # Required for /play (portal plants extras/ + tip assets) and desktop Magical Archive.
  local previews_tables="$OTC/data/assets/game-tables/spells-previews.json"
  if [[ -f "$assets_dir/spells-previews.json" ]]; then
    :
  elif [[ -f "$src/spells-previews.json" ]]; then
    cp "$src/spells-previews.json" "$assets_dir/spells-previews.json"
  elif [[ -f "$previews_tables" ]]; then
    cp "$previews_tables" "$assets_dir/spells-previews.json"
  else
    echo "[assets] ERROR: no spells-previews.json — run: make extract EXTRACT_FLAGS=--spells" >&2
    exit 1
  fi
  # Loose CDN fallback for /play (portal ensureSpellsExtrasFromCdn).
  mkdir -p "$SLICE/extras"
  [[ -f "$assets_dir/spells.json" ]] && cp "$assets_dir/spells.json" "$SLICE/extras/spells.json"
  cp "$assets_dir/spells-previews.json" "$SLICE/extras/spells-previews.json"
  echo "[assets] extras/spells*.json → $SLICE/extras"

  if command -v shasum >/dev/null 2>&1; then
    shasum -a 256 "$assets_dir/catalog-content.json" | awk '{print $1}' >"$assets_dir/assets.json.sha256"
  elif command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$assets_dir/catalog-content.json" | awk '{print $1}' >"$assets_dir/assets.json.sha256"
  else
    printf 'content-things-%s\n' "$VERSION" >"$assets_dir/assets.json.sha256"
  fi

  # CIP: Resources/sounds is a sibling of Resources/assets (not nested under assets).
  # make extract writes the same layout to data/sounds/ (CIP-flat).
  local sounds=""
  [[ -f "$OTC/data/sounds/catalog-sound.json" ]] && sounds="$OTC/data/sounds"
  if [[ -n "$sounds" ]]; then
    mkdir -p "$tree/Contents/Resources/sounds"
    rsync -a "$sounds/" "$tree/Contents/Resources/sounds/"
    echo "[assets] sounds → Contents/Resources/sounds"
  else
    echo "[assets] WARN: no sound bank (make extract); the client stays silent" >&2
  fi

  # Verdana for WASM (desktop has system fonts). qtclient-only tip files.
  local fonts="$tree/Contents/Resources/assets/fonts"
  mkdir -p "$fonts"
  copy_font() {
    local src_font="$1" dest_name="$2"
    [[ -f "$src_font" ]] || return 1
    cp "$src_font" "$fonts/$dest_name"
  }
  copy_font "/System/Library/Fonts/Supplemental/Verdana.ttf" Verdana.ttf \
    || copy_font "/Library/Fonts/Verdana.ttf" Verdana.ttf \
    || copy_font "/usr/share/fonts/truetype/msttcorefonts/Verdana.ttf" Verdana.ttf \
    || true
  copy_font "/System/Library/Fonts/Supplemental/Verdana Bold.ttf" Verdana-Bold.ttf \
    || copy_font "/usr/share/fonts/truetype/msttcorefonts/Verdana_Bold.ttf" Verdana-Bold.ttf \
    || true
  copy_font "/System/Library/Fonts/Supplemental/Verdana Italic.ttf" Verdana-Italic.ttf \
    || copy_font "/usr/share/fonts/truetype/msttcorefonts/Verdana_Italic.ttf" Verdana-Italic.ttf \
    || true
  copy_font "/System/Library/Fonts/Supplemental/Verdana Bold Italic.ttf" Verdana-Bold-Italic.ttf \
    || copy_font "/usr/share/fonts/truetype/msttcorefonts/Verdana_Bold_Italic.ttf" Verdana-Bold-Italic.ttf \
    || true
  if [[ -f "$fonts/Verdana.ttf" ]]; then
    echo "[assets] fonts → Contents/Resources/assets/fonts"
  else
    echo "[assets] WARN: Verdana not found on this machine; browser text will not match desktop" >&2
    rmdir "$fonts" 2>/dev/null || true
  fi

  # No --prefix: paths are already CIP package-relative.
  rm -rf "$SLICE/content" "$SLICE/packs" "$SLICE/.qtclient/v3" "$SLICE/assets/things"
  python3 "$SCRIPT_DIR/content_store.py" --root "$tree" --out "$SLICE" --name content-things \
    --revision auto --engine "$VERSION" --prefix ""
  cleanup_tree
  trap - RETURN
}

publish_store() {
  local src="${QTCAAC_STORE_IMAGES:-}"
  if [[ -z "$src" || ! -d "$src/64" ]]; then
    echo "[assets] store missing — set QTCAAC_STORE_IMAGES to a tree with 13/ 32/ 64/ home/" >&2
    exit 1
  fi
  # CIP path: /images/store/{size}/…
  local dest="$SLICE/images/store"
  mkdir -p "$dest"
  rsync -aL --delete --exclude '*.md' "$src/" "$dest/"
  # Legacy tip path for one-release compatibility.
  mkdir -p "$SLICE/assets"
  rm -rf "$SLICE/assets/store"
  ln -sfn ../images/store "$SLICE/assets/store" 2>/dev/null \
    || rsync -aL --delete "$dest/" "$SLICE/assets/store/"
  # Webshop payment art placeholders (CIP /images/payment/).
  mkdir -p "$SLICE/images/payment"
  if [[ -n "${QTCAAC_PAYMENT_IMAGES:-}" && -d "$QTCAAC_PAYMENT_IMAGES" ]]; then
    rsync -aL --exclude '*.md' "$QTCAAC_PAYMENT_IMAGES/" "$SLICE/images/payment/"
  fi
  echo "[assets] store → $dest (+ assets/store alias, images/payment)"
}

# AAC sprite slice rendered by tools/publish/aac/<name>.py into
# $QTCLIENT_AAC_DIR/<name>, published under a revisioned path.
publish_rendered() {
  local name="$1" src="${QTCLIENT_AAC_DIR:-$OTC/data/aac}/$1"
  if [[ ! -f "$src/.revision" ]]; then
    echo "[assets] $name missing — run: python3 $OTC/tools/publish/aac/$name.py" >&2
    exit 1
  fi
  local rev
  rev="$(tr -d '[:space:]' <"$src/.revision")"
  local dest="$SLICE/assets/$name"
  rm -rf "$dest"
  mkdir -p "$dest/$rev"
  rsync -a --exclude .revision "$src/" "$dest/$rev/"
  cat >"$dest/manifest.json" <<EOF
{
  "revision": "${rev}",
  "path": "${rev}/"
}
EOF
  echo "[assets] $name ${rev} → $dest"
}

things_revision() {
  python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["revision"])' \
    "$SLICE/.qtclient/v3/content-things.json"
}

write_pointer() {
  [[ -f "$SLICE/.qtclient/v3/content-things.json" ]] || return 0
  cat >"$SLICE/.qtclient/assets.json" <<EOF
{
  "assetsRevision": "$(things_revision)",
  "clientVersion": "${VERSION}",
  "builtAt": "$(date -u +%Y-%m-%dT%H:%M:%SZ)"
}
EOF
}

push_image() {
  command -v docker >/dev/null || { echo "missing: docker" >&2; exit 1; }
  if [[ ! -f "$SLICE/.qtclient/v3/content-things.json" || ! -d "$SLICE/images/store" \
    || ! -f "$SLICE/assets/outfits/manifest.json" || ! -f "$SLICE/assets/items/manifest.json" ]]; then
    echo "[assets] --push needs things, images/store, outfits and items published into $SLICE" >&2
    exit 1
  fi
  local rev
  rev="$(things_revision)"
  # Tags are immutable: hash every part, not just the things revision.
  local digest
  digest="$(cd "$SLICE" && find assets .qtclient/v3 -type f ! -path 'assets/outfits/*/*/*' ! -path 'assets/items/*/*' \
    -print0 | sort -z | xargs -0 shasum -a 256 | shasum -a 256 | cut -c1-8)"
  local tag="${rev:0:12}-${digest}"
  echo "[assets] pushing ${IMAGE}:${tag} (+ :latest)"
  printf 'FROM scratch\nCOPY . /\n' | docker buildx build --platform linux/amd64 \
    -t "${IMAGE}:${tag}" -t "${IMAGE}:latest" --push -f - "$SLICE"

  echo "[assets] publish with: gh workflow run release.yml -R qtclient/release -f components=assets"
}

mkdir -p "$SLICE"

if [[ -z "$ONLY" || "$ONLY" == "things" ]]; then publish_things; fi
if [[ -z "$ONLY" || "$ONLY" == "store" ]]; then publish_store; fi
if [[ -z "$ONLY" || "$ONLY" == "outfits" ]]; then publish_rendered outfits; fi
if [[ -z "$ONLY" || "$ONLY" == "items" ]]; then publish_rendered items; fi
write_pointer
if [[ "$PUSH" == "1" ]]; then push_image; fi

echo "[assets] done → $SLICE"
