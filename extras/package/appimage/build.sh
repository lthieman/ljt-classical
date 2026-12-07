#!/bin/sh
# One-command LJT-Classical AppImage build (needs podman or docker + network).
#
#   extras/package/appimage/build.sh            # -> ./ljt-classical-build/out/*.AppImage
#
# Env: WORK=dir (default ./ljt-classical-build), MEDIALIBRARY_DIR=path to the
# medialibrary checkout (default: ../medialibrary next to this repo).
# Only COMMITTED changes of both repos are built (the container clones HEAD).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
VLC_DIR=$(cd "$HERE/../../.." && pwd)
ML_DIR=$(cd "${MEDIALIBRARY_DIR:-$VLC_DIR/../medialibrary}" && pwd)
WORK=${WORK:-$PWD/ljt-classical-build}
CE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || { echo "need podman or docker" >&2; exit 1; })}
mkdir -p "$WORK/tools" "$WORK/out"
WORK=$(cd "$WORK" && pwd)

echo "== build image"
"$CE" build -q -t ljt-classical-build -f "$HERE/Containerfile" "$HERE" >/dev/null

echo "== fetch packaging tools"
GH=https://github.com
for u in linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage \
         linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage \
         AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage; do
    f="$WORK/tools/$(basename "$u")"
    [ -x "$f" ] || { curl -fsSL -o "$f" "$GH/$u" && chmod +x "$f"; }
done

echo "== build + package (first run takes a long while)"
# (rootless podman maps container root to you, so files in $WORK are yours)
"$CE" run --rm \
    -v "$VLC_DIR:/src/vlc:ro" -v "$ML_DIR:/src/medialibrary:ro" \
    -v "$HERE/container-build.sh:/container-build.sh:ro" \
    -v "$WORK:/work:Z" ljt-classical-build sh /container-build.sh
ls -lh "$WORK"/out/*.AppImage
