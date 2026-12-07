#!/bin/sh
# Smoke-test an AppImage on several distros using throw-away containers.
#
#   extras/package/appimage/test-distros.sh path/to/LJT-Classical-x86_64.AppImage
#
# Needs podman (or docker), network access and a running X11/XWayland session
# (DISPLAY, XAUTHORITY). A window opens for ~25 s per distro. Rendering is
# software (llvmpipe) and audio is a dummy device: this checks that the image
# starts, that the Qt interface gets an OpenGL context and that the media
# library initialises, not playback quality or GPU drivers.
set -u
APPIMAGE=$(readlink -f "${1:?usage: $0 path/to/AppImage}")
CE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || { echo "need podman or docker" >&2; exit 1; })}
: "${DISPLAY:?needs a graphical session}" "${XAUTHORITY:?XAUTHORITY not set}"
SND=$(mktemp -d); trap 'rm -rf "$SND"' EXIT
# one second of silence as the test "song"
python3 - "$SND/test.wav" <<'PY'
import sys, wave
w = wave.open(sys.argv[1], 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(8000)
w.writeframes(b'\0\0' * 8000); w.close()
PY

fail=0
test_distro() { # name base-image install-command
    name=$1; base=$2; cmd=$3
    printf 'FROM %s\nRUN %s\n' "$base" "$cmd" | "$CE" build -q -t "ljt-test-$name" -f - /tmp >/dev/null 2>&1 \
        || { echo "$name: FAIL (could not build test image)"; fail=1; return; }
    out=$("$CE" run --rm --userns=keep-id -e HOME=/tmp/h -e DISPLAY="$DISPLAY" -e XAUTHORITY=/tmp/xauth \
        -e QT_QPA_PLATFORM=xcb -e APPIMAGE_EXTRACT_AND_RUN=1 \
        -v /tmp/.X11-unix:/tmp/.X11-unix -v "$XAUTHORITY:/tmp/xauth:ro" \
        -v "$APPIMAGE:/app.AppImage:ro" -v "$SND:/snd:ro" "ljt-test-$name" sh -c '
        mkdir -p $HOME; timeout 25 /app.AppImage -vv --aout=dummy /snd/test.wav >/tmp/o.log 2>&1
        echo "GL=$(grep -c "Created OpenGL context" /tmp/o.log) ML=$(grep -c "MediaLibrary successfully initialized" /tmp/o.log) LOADERR=$(grep -ci "cannot load plug-in\|svg icon engine" /tmp/o.log)"')
    gl=${out#GL=}; gl=${gl%% *}; ml=${out#*ML=}; ml=${ml%% *}; err=${out#*LOADERR=}
    if [ "${gl:-0}" -ge 1 ] 2>/dev/null && [ "${ml:-0}" -ge 1 ] 2>/dev/null && [ "${err:-1}" = 0 ]; then
        echo "$name: ok ($out)"
    else
        echo "$name: FAIL ($out)"; fail=1
    fi
}

# Minimal "desktop" library sets, i.e. what the AppImage expects the host to provide.
test_distro ubuntu-22.04 docker.io/library/ubuntu:22.04 \
    "apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends libx11-6 libxcb1 libgl1 libegl1 libgl1-mesa-dri libdrm2 libfontconfig1 libfreetype6 libharfbuzz0b libfribidi0 libasound2 libwayland-client0 libdbus-1-3 libglib2.0-0 >/dev/null"
test_distro fedora docker.io/library/fedora:latest \
    "dnf install -y -q libX11 libxcb mesa-libGL mesa-libEGL mesa-dri-drivers libdrm fontconfig freetype harfbuzz fribidi alsa-lib libwayland-client dbus-libs glib2"
test_distro arch docker.io/library/archlinux:latest \
    "pacman -Syu --noconfirm --quiet libx11 libxcb mesa libglvnd libdrm fontconfig freetype2 harfbuzz fribidi alsa-lib wayland dbus glib2"
exit $fail
