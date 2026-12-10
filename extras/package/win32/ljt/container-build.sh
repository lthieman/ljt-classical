#!/bin/sh
# Runs inside the VideoLAN mingw-w64 image (see build.sh).
set -eu
git config --global --add safe.directory '*'
if [ -d /work/vlc-src/.git ]; then
    git -C /work/vlc-src fetch -q /src/vlc HEAD
    git -C /work/vlc-src reset -q --hard FETCH_HEAD
else
    git clone -q /src/vlc /work/vlc-src
fi
VER=$(sed -n 's/^LJT_VERSION="\(.*\)"/\1/p' /work/vlc-src/configure.ac)
[ -n "$VER" ] || { echo "LJT_VERSION not found in configure.ac" >&2; exit 1; }

(cd /work/vlc-src && ./bootstrap >/work/bootstrap.log 2>&1)
mkdir -p /work/build && cd /work/build
# RELEASE=yes: optimized build (build.sh defaults to a debug one)
RELEASE=yes /work/vlc-src/extras/package/win32/build.sh -a x86_64
cd win64
make -j"$JOBS" package-win-strip

# The portable zip: unpack anywhere and run ljt-classical.exe. The "portable" folder keeps the
# settings next to the program; delete it to use %APPDATA%\ljt-classical instead.
NAME=LJT-Classical-$VER-win64
rm -rf "/work/stage/$NAME" "/work/out/$NAME.zip"
mkdir -p "/work/stage/$NAME"
cp -r vlc-*-dev/. "/work/stage/$NAME/"
rm -rf "/work/stage/$NAME/sdk"
mkdir "/work/stage/$NAME/portable"
sed "s/@VERSION@/$VER/" /ljt/README-WINDOWS.txt | unix2dos > "/work/stage/$NAME/README-WINDOWS.txt"
(cd /work/stage && zip -qr "/work/out/$NAME.zip" "$NAME")
chown -R "$HOST_UID:$HOST_GID" /work/out /work/stage /work/build /work/vlc-src /work/bootstrap.log 2>/dev/null || true
