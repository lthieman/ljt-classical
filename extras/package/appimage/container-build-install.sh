#!/bin/sh
# runs inside the container; sources are mounted read-only at /src
set -eu
P=/opt/ljt-classical
mkdir -p /work && cd /work
rm -rf ml-src vlc-src
git clone -q --depth 1 file:///src/medialibrary ml-src 2>/dev/null || cp -a /src/medialibrary ml-src
git clone -q --depth 1 file:///src/vlc vlc-src
meson setup ml-build ml-src --prefix=$P --libdir=lib --buildtype=release -Dlibvlc=disabled -Dtests=disabled
ninja -C ml-build install
cd vlc-src && ./bootstrap && mkdir -p ../vlc-build && cd ../vlc-build
../vlc-src/configure --prefix=$P --enable-medialibrary PKG_CONFIG_PATH=$P/lib/pkgconfig:$PKG_CONFIG_PATH
make -j"$(nproc)"
make install
