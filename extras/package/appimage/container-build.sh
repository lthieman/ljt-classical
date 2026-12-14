#!/bin/sh
# Runs INSIDE the build container (started by build.sh): builds the medialibrary
# and VLC into /opt/ljt-classical, then packs the AppImage into /work/out.
set -eu
P=/opt/ljt-classical
cd /work

# Work on committed state of the two repos; keep build trees for fast rebuilds.
sync_repo() { # name
    if [ -d "$1-src/.git" ]; then
        git -C "$1-src" fetch -q "/src/$1" HEAD && git -C "$1-src" reset -q --hard FETCH_HEAD
    else
        git clone -q --depth 1 "file:///src/$1" "$1-src"
    fi
}
sync_repo medialibrary
sync_repo vlc

[ -d ml-build ] || meson setup ml-build medialibrary-src --prefix=$P --libdir=lib \
    --buildtype=release -Dlibvlc=disabled -Dtests=disabled
ninja -C ml-build install

if [ ! -f vlc-build/Makefile ]; then
    (cd vlc-src && ./bootstrap)
    mkdir -p vlc-build && cd vlc-build
    # -z now: resolve every symbol when a library loads and make the relocation tables
    # read-only (full RELRO), so they cannot be overwritten to redirect calls
    ../vlc-src/configure --prefix=$P --enable-medialibrary --enable-update-check \
        LDFLAGS="${LDFLAGS:-} -Wl,-z,relro -Wl,-z,now" \
        PKG_CONFIG_PATH=$P/lib/pkgconfig:$PKG_CONFIG_PATH
    cd ..
fi
make -C vlc-build -j"$(nproc)"
make -C vlc-build install

# AppImage tools are AppImages themselves; there is no FUSE in a container.
for f in /work/tools/*.AppImage; do
    ln -sf "$f" "/usr/local/bin/$(basename "$f" -x86_64.AppImage)"
done
export APPIMAGE_EXTRACT_AND_RUN=1 QMAKE=/opt/qt/6.8.3/gcc_64/bin/qmake6
export QML_SOURCES_PATHS=/work/vlc-src/modules/gui/qt
export PREFIX=$P OUT=/work/out KEEP_APPDIR=/tmp/appdir
mkdir -p /work/out /tmp/t && cd /tmp/t
sh /work/vlc-src/extras/package/appimage/build-appimage.sh
sh /work/vlc-src/extras/package/appimage/build-deb.sh /tmp/appdir
