#!/bin/sh
# Runs inside the VideoLAN mingw-w64 image (see build.sh).
set -eu
git config --global --add safe.directory '*'
if [ -d /vlc-src/.git ]; then
    git -C /vlc-src fetch -q /src/vlc HEAD
    git -C /vlc-src reset -q --hard FETCH_HEAD
else
    git clone -q /src/vlc /vlc-src
fi
VER=$(sed -n 's/^LJT_VERSION="\(.*\)"/\1/p' /vlc-src/configure.ac)
[ -n "$VER" ] || { echo "LJT_VERSION not found in configure.ac" >&2; exit 1; }

(cd /vlc-src && ./bootstrap >/build/bootstrap.log 2>&1)
mkdir -p /build && cd /build
# RELEASE=yes: optimized build (build.sh defaults to a debug one)
RELEASE=yes /vlc-src/extras/package/win32/build.sh -a x86_64
cd win64
make -j"$JOBS" package-win-strip

# The portable zip: unpack anywhere and run ljt-classical.exe. The "portable" folder keeps the
# settings next to the program; delete it to use %APPDATA%\ljt-classical instead.
NAME=LJT-Classical-$VER-win64
rm -rf "/build/stage/$NAME" "/out/$NAME.zip"
mkdir -p "/build/stage/$NAME"
cp -r vlc-*-dev/. "/build/stage/$NAME/"
rm -rf "/build/stage/$NAME/sdk"
mkdir "/build/stage/$NAME/portable"
sed "s/@VERSION@/$VER/" /ljt/README-WINDOWS.txt | unix2dos > "/build/stage/$NAME/README-WINDOWS.txt"
(cd /build/stage && zip -qr "/out/$NAME.zip" "$NAME")
[ -z "${HOST_UID:-}" ] || chown -R "$HOST_UID:$HOST_GID" /out /build/stage /build /vlc-src /build/bootstrap.log 2>/dev/null || true
