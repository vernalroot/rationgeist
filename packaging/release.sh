#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(sed -nE 's/^project\(Rationgeist VERSION ([0-9.]+).*/v\1/p' CMakeLists.txt)
[[ -n "$version" && -z "$(git status --porcelain)" ]] || { echo "Commit your changes first." >&2; exit 1; }
[[ "$(git ls-remote origin refs/heads/main | cut -f1)" == "$(git rev-parse HEAD)" ]] || {
  echo "Push the release commit to main first." >&2; exit 1;
}
packaging/check.sh
gh release create "$version" --target "$(git rev-parse HEAD)" --title "Rationgeist $version" \
    --generate-notes dist/Rationgeist-x86_64{,-compat}.AppImage{,.sha256} packaging/install.sh
