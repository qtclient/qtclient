#!/bin/sh
# @APP@ @VERSION@ installer: run it with `sh <this file>`.
# Installs the launcher for this user (no root: the launcher updates its own
# directory); the launcher downloads the game on first start.
set -eu

[ "$(uname -s)" = Linux ] && [ "$(uname -m)" = x86_64 ] || {
  echo "@APP@ needs 64-bit (x86-64) Linux." >&2
  exit 1
}
[ "$(id -u)" != 0 ] || {
  echo "Run this installer as your normal user, not as root." >&2
  exit 1
}

data="${XDG_DATA_HOME:-$HOME/.local/share}"
dest="$data/@ID@-launcher"
bin="$HOME/.local/bin"

mkdir -p "$data/applications" "$bin"
tmp="$(mktemp -d "$data/.@ID@-install.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
echo "Installing @APP@ to $dest"
tail -n +@PAYLOAD_LINE@ "$0" | tar -xzf - -C "$tmp"
chmod 755 "$tmp"
# Replace the whole directory: version markers a self-update left would describe
# another launcher.
rm -rf "$dest"
mv "$tmp" "$dest"
trap - EXIT

cat > "$data/applications/@ID@.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=@APP@
Exec="$dest/@EXECUTABLE@"
Icon=$dest/@ICON@
Categories=Game;
Terminal=false
DESKTOP
ln -sf "$dest/@EXECUTABLE@" "$bin/@ID@"

echo "Done. Start @APP@ from your applications menu or with: $bin/@ID@"
echo "To remove it: sh \"$dest/uninstall.sh\""
exit 0
