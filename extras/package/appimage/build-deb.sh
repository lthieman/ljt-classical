#!/bin/sh
# Build an LJT-Classical .deb from a finished AppDir (see build-appimage.sh,
# KEEP_APPDIR=...). The package is self-contained like the AppImage: the app and
# its Qt/VLC libraries live in /opt/ljt-classical, only basic desktop libraries
# (X11, GL, fontconfig, ...) come from the distribution. Build inside the same
# old-distro container as the AppImage so it installs on Ubuntu 22.04+/Debian 12+.
#
#   build-deb.sh /path/to/AppDir     # -> $OUT/ljt-classical_<version>_<arch>.deb
set -eu
APPDIR=$(cd "${1:?usage: $0 AppDir}" && pwd)
OUT=${OUT:-$PWD}
SRC=$(cd "$(dirname "$0")/../../.." && pwd)
VERSION=${DEB_VERSION:-$(sed -n 's/^LJT_VERSION="\(.*\)"/\1/p' "$SRC/configure.ac")}
ARCH=$(dpkg --print-architecture)
ROOT=$(mktemp -d); trap 'rm -rf "$ROOT"' EXIT
OPT=$ROOT/opt/ljt-classical

mkdir -p "$OPT" "$ROOT/usr/bin" "$ROOT/usr/share" "$ROOT/DEBIAN"
# AppRun may be linuxdeploy's wrapper (AppRun.wrapped + apprun-hooks/), keep them all
for f in "$APPDIR"/*; do
    case $f in *.desktop|*.png|*.svg) ;; *) cp -a "$f" "$OPT/" ;; esac
done
cp -a "$APPDIR"/.DirIcon "$OPT/" 2>/dev/null || true

# Desktop integration belongs in /usr/share, not under /opt
for d in applications icons metainfo solid; do
    [ -d "$OPT/usr/share/$d" ] && mv "$OPT/usr/share/$d" "$ROOT/usr/share/$d"
done
for f in "$ROOT"/usr/share/applications/*.desktop "$ROOT"/usr/share/solid/actions/*.desktop; do
    [ -f "$f" ] && sed -i 's#/opt/ljt-classical/bin/ljt-classical#ljt-classical#' "$f"
done
# a real script, not a symlink: AppRun locates its files relative to $0
printf '#!/bin/sh\nexec /opt/ljt-classical/AppRun "$@"\n' > "$ROOT/usr/bin/ljt-classical"
chmod 755 "$ROOT/usr/bin/ljt-classical"

# apt repository, so later versions arrive with "apt upgrade". The sources file is a
# conffile: delete it (or the key) to opt out, dpkg will not put it back.
mkdir -p "$ROOT/etc/apt/sources.list.d" "$ROOT/usr/share/keyrings"
cp "$(dirname "$0")/ljt-classical-archive-keyring.gpg" "$ROOT/usr/share/keyrings/ljt-classical-archive-keyring.gpg"
cat > "$ROOT/etc/apt/sources.list.d/ljt-classical.list" <<'EOF'
# LJT-Classical updates (https://lthieman.github.io/ljt-classical). Remove this file to stop using the repository.
deb [signed-by=/usr/share/keyrings/ljt-classical-archive-keyring.gpg] https://lthieman.github.io/ljt-classical stable main
EOF
echo /etc/apt/sources.list.d/ljt-classical.list > "$ROOT/DEBIAN/conffiles"

SIZE=$(du -sk "$ROOT" | cut -f1)
cat > "$ROOT/DEBIAN/control" <<EOF
Package: ljt-classical
Version: $VERSION
Architecture: $ARCH
Maintainer: LJT-Classical contributors <noreply@users.noreply.github.com>
Installed-Size: $SIZE
Section: sound
Priority: optional
Homepage: https://github.com/lthieman/ljt-classical
Depends: libc6 (>= 2.35), libx11-6, libxcb1, libgl1, libegl1, libfontconfig1, libfreetype6, libharfbuzz0b, libfribidi0, libasound2t64 | libasound2, libwayland-client0, libdrm2, libdbus-1-3, libglib2.0-0
Recommends: libgl1-mesa-dri, fonts-dejavu-core, pipewire-pulse | pulseaudio
Description: Classical-music player based on VLC
 LJT-Classical organises your music by composer, work, movement and
 recording. It is an independent fork of VLC media player and is not an
 official VideoLAN release. Self-contained: installs under /opt/ljt-classical.
EOF
cat > "$ROOT/DEBIAN/postinst" <<'EOF'
#!/bin/sh
set -e
if [ "$1" = configure ]; then
    # refresh the plugin cache for this machine
    LD_LIBRARY_PATH=/opt/ljt-classical/usr/lib /opt/ljt-classical/usr/libexec/vlc/vlc-cache-gen \
        /opt/ljt-classical/usr/lib/vlc/plugins >/dev/null 2>&1 || true
fi
exit 0
EOF
cat > "$ROOT/DEBIAN/preinst" <<'EOF'
#!/bin/sh
set -e
# From 0.1.9 the package ships the apt source itself. If the user added the same source by hand
# (README instructions), move theirs out of the way so dpkg does not ask about a "modified" file.
case "$1" in install|upgrade)
    list=/etc/apt/sources.list.d/ljt-classical.list
    if [ -f "$list" ] && grep -q lthieman.github.io "$list" \
       && { [ -z "${2:-}" ] || dpkg --compare-versions "$2" lt 0.1.9; }; then
        mv -f "$list" "$list.manual-backup"
    fi ;;
esac
exit 0
EOF
chmod 755 "$ROOT/DEBIAN/postinst" "$ROOT/DEBIAN/preinst"

find "$ROOT" -type d -exec chmod 755 {} +
find "$ROOT" -type f ! -perm -u+x -exec chmod 644 {} +
find "$ROOT" -type f -perm -u+x -exec chmod 755 {} +
chmod 755 "$ROOT/DEBIAN/postinst" "$ROOT/DEBIAN/preinst"
mkdir -p "$OUT"
dpkg-deb --root-owner-group -Zxz -z6 --build "$ROOT" "$OUT/ljt-classical_${VERSION}_${ARCH}.deb"
