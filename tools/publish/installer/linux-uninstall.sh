#!/bin/sh
# Removes the @APP@ launcher installed by the @APP@ installer.
set -eu
data="${XDG_DATA_HOME:-$HOME/.local/share}"
dest="$data/@ID@-launcher"
game="@DATA_DIR@"

rm -f "$data/applications/@ID@.desktop"
[ "$(readlink "$HOME/.local/bin/@ID@" || true)" != "$dest/@EXECUTABLE@" ] || rm -f "$HOME/.local/bin/@ID@"
rm -rf "$dest"
echo "@APP@ was removed."

# The game itself (packages/, options, minimap). Stock launchers share CipSoft's
# directory and never offer this.
if [ -n "$game" ] && [ -d "$data/$game" ]; then
  answer=n
  if [ -t 0 ]; then
    printf 'Also delete the downloaded game, your options and your minimap? [y/N] '
    read -r answer || answer=n
  fi
  case "$answer" in
    [yY]*) rm -rf "${data:?}/$game" "${XDG_CONFIG_HOME:-$HOME/.config}/$game.conf" ;;
    *) echo "Kept $data/$game" ;;
  esac
fi
