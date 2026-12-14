#!/bin/sh
# Build an LJT-Classical AppImage from a private-prefix install.
#
#   PREFIX=/opt/ljt-classical extras/package/appimage/build-appimage.sh
#
# Needs linuxdeploy, linuxdeploy-plugin-qt and appimagetool on PATH (or set
# LINUXDEPLOY=... APPIMAGETOOL=...). For wide distro compatibility build the
# install AND run this script inside an OLD distro container (e.g. Ubuntu
# 22.04 / Debian 12): an AppImage only runs on systems whose glibc is at
# least as new as the one it was built on.
set -eu
PREFIX=${PREFIX:?set PREFIX to the private install prefix}
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${OUT:-$PWD}
APPDIR=$(mktemp -d)/LJT-Classical.AppDir
trap 'rm -rf "$(dirname "$APPDIR")"' EXIT

mkdir -p "$APPDIR/usr"
cp -a "$PREFIX/bin" "$PREFIX/lib" "$PREFIX/libexec" "$PREFIX/share" "$APPDIR/usr/"
# Not needed at run time
rm -rf "$APPDIR/usr/include" "$APPDIR/usr/lib/pkgconfig" "$APPDIR/usr/share/man"
find "$APPDIR/usr/lib" -name '*.la' -delete

# Leave out the plugins and Lua scripts listed in ljt-excluded.txt (before linuxdeploy,
# so their libraries are not bundled either)
sh "$HERE/../prune-excluded.sh" "$APPDIR/usr/lib/vlc/plugins" "$APPDIR/usr/libexec/vlc/lua"

install -m755 "$HERE/AppRun" "$APPDIR/AppRun"
cp "$PREFIX/share/applications/ljt-classical.desktop" "$APPDIR/"
cp "$PREFIX/share/icons/hicolor/256x256/apps/ljt-classical.png" "$APPDIR/"

# Shrink: debug symbols make the Qt plugin alone ~280 MB.
find "$APPDIR/usr/lib" -name '*.so*' -type f -exec strip --strip-unneeded {} + 2>/dev/null || true
find "$APPDIR/usr/bin" -type f -exec strip --strip-unneeded {} + 2>/dev/null || true

# Pull in every shared library the binary and all plugins need, plus Qt.
export QML_SOURCES_PATHS=${QML_SOURCES_PATHS:-}
# SVG icons (icon engine) are loaded dynamically, so name the module explicitly
export EXTRA_QT_MODULES=${EXTRA_QT_MODULES:-'svg'}
# Wayland-only sessions (no XWayland) need Qt's Wayland platform plugins too
export EXTRA_PLATFORM_PLUGINS=${EXTRA_PLATFORM_PLUGINS:-'libqwayland-generic.so;libqwayland-egl.so'}
export NO_STRIP=1
PLUGINS=$(find "$APPDIR/usr/lib/vlc/plugins" -name '*.so' | sed 's/^/--library=/' | tr '\n' ' ')
${LINUXDEPLOY:-linuxdeploy} --appdir "$APPDIR" --plugin qt $PLUGINS \
    --desktop-file "$APPDIR/ljt-classical.desktop" --icon-file "$APPDIR/ljt-classical.png"

# linuxdeploy-plugin-qt does not deploy Qt's Wayland shell/decoration/graphics
# plugins, neither via EXTRA_QT_MODULES=waylandclient nor EXTRA_PLATFORM_PLUGINS
# (tried), so copy them (and let linuxdeploy resolve their libraries).
QTPLUGINS=$("${QMAKE:-qmake6}" -query QT_INSTALL_PLUGINS)
for d in wayland-shell-integration wayland-decoration-client wayland-graphics-integration-client; do
    if [ -d "$QTPLUGINS/$d" ] && [ -d "$APPDIR/usr/plugins/platforms" ]; then
        mkdir -p "$APPDIR/usr/plugins/$d" && cp -a "$QTPLUGINS/$d/." "$APPDIR/usr/plugins/$d/"
    fi
done

# Regenerate the plugin cache for the bundled plugins.
LD_LIBRARY_PATH="$APPDIR/usr/lib" "$APPDIR/usr/libexec/vlc/vlc-cache-gen" "$APPDIR/usr/lib/vlc/plugins" || true

# Let build-deb.sh reuse the finished AppDir
if [ -n "${KEEP_APPDIR:-}" ]; then rm -rf "$KEEP_APPDIR"; cp -a "$APPDIR" "$KEEP_APPDIR"; fi

ARCH=${ARCH:-$(uname -m)} ${APPIMAGETOOL:-appimagetool} "$APPDIR" "$OUT/LJT-Classical-$(uname -m).AppImage"
