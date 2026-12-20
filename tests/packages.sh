#!/usr/bin/env bash
# Check that both runtimes can read the actual filesystem in each package.
set -euo pipefail
export HOME="$(mktemp -d)"
trap 'rm -rf "$HOME"' EXIT
export PATH="$PWD/tests:$PATH"
for image in "$PWD"/dist/Rationgeist-x86_64{,-compat}.AppImage; do
    echo "Checking ${image##*/}"
    mkdir -p "$HOME/case"
    (
        cd "$HOME/case"
        qemu-x86_64 "$image" --appimage-extract >/dev/null
        squashfs-root/AppRun --version
        squashfs-root/AppRun --check | grep -F '68% left'
    )
    rm -rf "$HOME/case"
done
