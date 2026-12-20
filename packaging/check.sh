#!/usr/bin/env bash
# The build and tests run with only the project mounted. No Codex login needed.
set -euo pipefail
cd "$(dirname "$0")/.."
docker build --build-arg BUILD_UID="$(id -u)" -q -t rationgeist-build:22.04 -f packaging/Dockerfile packaging
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp/rg-home -v "$PWD:/src" \
    rationgeist-build:22.04 bash -ec 'packaging/build.sh && tests/packages.sh && timeout 45 tests/smoke.sh'
docker run --rm --network none -u "$(id -u):$(id -g)" -v "$PWD:/src:ro" \
    -v "$PWD/tests/release-fixture:/usr/bin/curl:ro" \
    rationgeist-build:22.04 timeout 40 tests/update-failures.sh
(cd dist && sha256sum -c ./*.sha256)
