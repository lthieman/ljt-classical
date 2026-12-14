#!/bin/sh
# One-command LJT-Classical Windows (x86_64) build -> portable .zip.
# Needs podman or docker and network. Cross-compiles in VideoLAN's mingw-w64 image.
#
#   extras/package/win32/ljt/build.sh        # -> ../ljt-classical-win-build/out/LJT-Classical-<version>-win64.zip
#
# Env: WORK=dir (default: ljt-classical-win-build next to this checkout), JOBS=n (default: all cores).
# Only COMMITTED changes are built (the container clones HEAD). The first run builds all
# dependencies from source and takes hours; later runs reuse $WORK/build and $WORK/vlc-src.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
VLC_DIR=$(cd "$HERE/../../../.." && pwd)
WORK=${WORK:-$VLC_DIR/../ljt-classical-win-build}
CE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || { echo "need podman or docker" >&2; exit 1; })}
# Pinned: bump on purpose (VideoLAN publishes a new tag with every toolchain update)
# the tag names the build, the digest makes it exact
IMG=registry.videolan.org/vlc-debian-win64-posix:20261109074440@sha256:a6c816c7caa8b6120f4161d519ff52678a1adcb42d18a5293106f5805c2f5b7f
mkdir -p "$WORK/out" "$WORK/vlc-src" "$WORK/build"
WORK=$(cd "$WORK" && pwd)

case "$CE" in *docker*) HOST_CHOWN=1 ;; esac
"$CE" pull -q "$IMG" >/dev/null
# (rootless podman maps container root to you; with docker the files are chowned back at the end)
"$CE" run --rm --user 0 \
    -e JOBS="${JOBS:-$(nproc)}" ${HOST_CHOWN:+-e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)"} \
    -v "$VLC_DIR:/src/vlc:ro" -v "$WORK/vlc-src:/vlc-src" -v "$WORK/build:/build" -v "$WORK/out:/out" \
    -v "$HERE:/ljt:ro" -w /build "$IMG" \
    sh /ljt/container-build.sh
ls -l "$WORK"/out/*.zip
