#!/usr/bin/env bash
# Run from a checkout after packaging, or beside the release files.
set -euo pipefail
cd "$(dirname "$0")"
if [[ -d ../dist && ! -f Rationgeist-x86_64.AppImage ]]; then cd ../dist; fi
name=Rationgeist-x86_64.AppImage
if command -v AppImageLauncher >/dev/null || [[ ! -f "$name" ]]; then
    name=Rationgeist-x86_64-compat.AppImage
fi
if [[ ! -f "$name" || ! -f "$name.sha256" ]]; then
    echo "Download $name and $name.sha256 beside this installer." >&2
    exit 1
fi
expected=$(awk 'NR==1{print $1}' "$name.sha256")
[[ "$expected" =~ ^[a-f0-9]{64}$ ]]
echo "$expected  $name" | sha256sum --check -
path="$HOME/.local/opt/rationgeist/Rationgeist.AppImage"
mkdir -p "$(dirname "$path")"
tmp=$(mktemp "$path.XXXXXXXX")
trap 'rm -f "$tmp"' EXIT
install -m 755 "$name" "$tmp"
APPIMAGELAUNCHER_DISABLE=1 "$tmp" --version
mv -f "$tmp" "$path"
APPIMAGELAUNCHER_DISABLE=1 "$path" --integrate
echo "Rationgeist is installed. Open it from your application menu."
echo "Start at login is enabled. You can turn it off in Settings."
