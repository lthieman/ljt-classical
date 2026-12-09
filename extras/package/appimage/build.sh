#!/bin/sh
# One-command LJT-Classical AppImage build (needs podman or docker + network).
#
#   extras/package/appimage/build.sh            # -> ../ljt-classical-build/out/ (.AppImage and .deb)
#
# Env: WORK=dir (default: ljt-classical-build next to this checkout), MEDIALIBRARY_DIR=path to the
# medialibrary checkout (default: ../medialibrary next to this repo).
# Only COMMITTED changes of both repos are built (the container clones HEAD).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
VLC_DIR=$(cd "$HERE/../../.." && pwd)
ML_DIR=$(cd "${MEDIALIBRARY_DIR:-$VLC_DIR/../medialibrary}" && pwd)
WORK=${WORK:-$VLC_DIR/../ljt-classical-build}
CE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || { echo "need podman or docker" >&2; exit 1; })}
mkdir -p "$WORK/tools" "$WORK/out"
WORK=$(cd "$WORK" && pwd)

echo "== build image"
"$CE" build -q -t ljt-classical-build -f "$HERE/Containerfile" "$HERE" >/dev/null

echo "== fetch packaging tools (pinned versions, SHA-256 verified)"
GH=https://github.com
# name|release path|sha256 -- bump all three together when upgrading a tool
for t in \
  "linuxdeploy-x86_64.AppImage|linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1|c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d" \
  "linuxdeploy-plugin-qt-x86_64.AppImage|linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1|15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724" \
  "appimagetool-x86_64.AppImage|AppImage/appimagetool/releases/download/1.9.1|ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0"; do
    name=${t%%|*}; rest=${t#*|}; path=${rest%%|*}; sum=${rest#*|}
    f="$WORK/tools/$name"
    if [ ! -f "$f" ] || [ "$(sha256sum "$f" | cut -d' ' -f1)" != "$sum" ]; then
        curl -fsSL -o "$f" "$GH/$path/$name"
        [ "$(sha256sum "$f" | cut -d' ' -f1)" = "$sum" ] || { rm -f "$f"; echo "checksum mismatch for $name" >&2; exit 1; }
    fi
    chmod +x "$f"
done

echo "== build + package (first run takes a long while)"
# (rootless podman maps container root to you, so files in $WORK are yours)
"$CE" run --rm \
    -v "$VLC_DIR:/src/vlc:ro" -v "$ML_DIR:/src/medialibrary:ro" \
    -v "$HERE/container-build.sh:/container-build.sh:ro" \
    -v "$WORK:/work:Z" ljt-classical-build sh /container-build.sh
ls -lh "$WORK"/out/*.AppImage
