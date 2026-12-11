#!/bin/sh
# Install the .deb in clean Debian/Ubuntu containers (dependencies come from apt)
# and smoke-test it. The distro's own `vlc` package is installed first, so file
# conflicts with it (dpkg refuses to overwrite) are caught too. Same requirements and checks as test-distros.sh.
#
#   extras/package/appimage/test-deb.sh path/to/ljt-classical_X_amd64.deb
set -u
DEB=$(readlink -f "${1:?usage: $0 path/to/file.deb}")
CE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || { echo "need podman or docker" >&2; exit 1; })}
: "${DISPLAY:?needs a graphical session}" "${XAUTHORITY:?XAUTHORITY not set}"
SND=$(mktemp -d); trap 'rm -rf "$SND"' EXIT
python3 - "$SND/test.wav" <<'PY'
import sys, wave
w = wave.open(sys.argv[1], 'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(8000)
w.writeframes(b'\0\0' * 8000); w.close()
PY
cp "$DEB" "$SND/pkg.deb"

fail=0
test_distro() { # name base-image
    name=$1; base=$2
    # Install exactly as a user would: apt resolves the Depends from the .deb.
    printf 'FROM %s\nCOPY pkg.deb /tmp/pkg.deb\nRUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends vlc && apt-get install -y -qq --no-install-recommends /tmp/pkg.deb libgl1-mesa-dri >/dev/null && test -f /etc/apt/sources.list.d/ljt-classical.list && test -f /usr/share/keyrings/ljt-classical-archive-keyring.gpg && apt-get install -y -qq ca-certificates >/dev/null && apt-get update >/tmp/upd 2>&1 && grep -q "^Get:.*lthieman.github.io\\|^Hit:.*lthieman.github.io" /tmp/upd && ! grep -q "^Err\\|^W:\\|NO_PUBKEY" /tmp/upd && rm /tmp/pkg.deb\n' "$base" \
        | "$CE" build -q -t "ljt-deb-$name" -f - "$SND" >/dev/null 2>&1 \
        || { echo "$name: FAIL (could not install the .deb)"; fail=1; return; }
    out=$("$CE" run --rm --userns=keep-id -e HOME=/tmp/h -e DISPLAY="$DISPLAY" -e XAUTHORITY=/tmp/xauth \
        -e QT_QPA_PLATFORM=xcb -v /tmp/.X11-unix:/tmp/.X11-unix -v "$XAUTHORITY:/tmp/xauth:ro" \
        -v "$SND:/snd:ro" "ljt-deb-$name" sh -c '
        mkdir -p $HOME; timeout 25 ljt-classical -vv --aout=dummy /snd/test.wav >/tmp/o.log 2>&1
        echo "GL=$(grep -c "Created OpenGL context" /tmp/o.log) ML=$(grep -c "MediaLibrary successfully initialized" /tmp/o.log) LOADERR=$(grep -ci "cannot load plug-in\|svg icon engine" /tmp/o.log)"')
    gl=${out#GL=}; gl=${gl%% *}; ml=${out#*ML=}; ml=${ml%% *}; err=${out#*LOADERR=}
    if [ "${gl:-0}" -ge 1 ] 2>/dev/null && [ "${ml:-0}" -ge 1 ] 2>/dev/null && [ "${err:-1}" = 0 ]; then
        echo "$name: ok ($out)"
    else
        echo "$name: FAIL ($out)"; fail=1
    fi
}
test_distro ubuntu-22.04 docker.io/library/ubuntu:22.04
test_distro ubuntu-24.04 docker.io/library/ubuntu:24.04
test_distro debian-12 docker.io/library/debian:12
exit $fail
