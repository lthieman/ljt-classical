#!/bin/sh
# Runs the medialibrary and VLC test suites in the same container image the packages
# are built in (needs podman or docker + network). Slow the first time (a full build).
#
#   extras/package/appimage/run-tests.sh
#
# Env: WORK=dir (default: ljt-classical-tests next to this checkout),
# MEDIALIBRARY_DIR=path to the medialibrary checkout (default: ../medialibrary).
# Only COMMITTED changes of both repos are tested (the container clones HEAD).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
VLC_DIR=$(cd "$HERE/../../.." && pwd)
ML_DIR=$(cd "${MEDIALIBRARY_DIR:-$VLC_DIR/../medialibrary}" && pwd)
WORK=${WORK:-$VLC_DIR/../ljt-classical-tests}
CE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || { echo "need podman or docker" >&2; exit 1; })}
mkdir -p "$WORK"
WORK=$(cd "$WORK" && pwd)

echo "== build image"
"$CE" build -q -t ljt-classical-build -f "$HERE/Containerfile" "$HERE" >/dev/null

echo "== build and run the tests"
"$CE" run --rm \
    -v "$VLC_DIR:/src/vlc:ro" -v "$ML_DIR:/src/medialibrary:ro" \
    -v "$HERE/container-tests.sh:/container-tests.sh:ro" \
    -v "$WORK:/work:Z" ljt-classical-build sh /container-tests.sh
