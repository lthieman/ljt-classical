#!/bin/sh
set -eu
mkdir -p /tmp/t && cd /tmp/t
for f in /work/tools/*.AppImage; do b=$(basename "$f" -x86_64.AppImage); ln -sf "$f" /usr/local/bin/$b; done
export APPIMAGE_EXTRACT_AND_RUN=1 QMAKE=/opt/qt/6.8.3/gcc_64/bin/qmake6
export QML_SOURCES_PATHS=/work/vlc-src/modules/gui/qt
export PREFIX=/opt/ljt-classical OUT=/work/out
exec sh /work/vlc-src/extras/package/appimage/build-appimage.sh
