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

# The zip: unpack anywhere and run ljt-classical.exe. Settings live in %APPDATA%\ljt-classical,
# so they survive updates. (Portable mode: an empty "portable" folder next to the exe; it is not
# shipped, because a new zip would then start with empty settings.)
NAME=LJT-Classical-$VER-win64
rm -rf "/build/stage/$NAME" "/out/$NAME.zip"
mkdir -p "/build/stage/$NAME"
cp -r vlc-*-dev/. "/build/stage/$NAME/"
rm -rf "/build/stage/$NAME/sdk"
# Leave out the plugins and Lua scripts listed in ljt-excluded.txt
sh /vlc-src/extras/package/prune-excluded.sh "/build/stage/$NAME/plugins" "/build/stage/$NAME/lua"
LIST=/vlc-src/extras/package/ljt-excluded-win.txt sh /vlc-src/extras/package/prune-excluded.sh "/build/stage/$NAME/plugins" "/build/stage/$NAME/lua"
# NEWS.txt is the upstream VLC change list (3.x to 4.0), not about this project: ship our own
rm -f "/build/stage/$NAME/NEWS.txt"
unix2dos < /vlc-src/CHANGELOG.md > "/build/stage/$NAME/CHANGELOG.txt"
# One readme: the Windows one replaces the GitHub README that the package step copies in
sed "s/@VERSION@/$VER/" /ljt/README-WINDOWS.txt | unix2dos > "/build/stage/$NAME/README.txt"
(cd /build/stage && zip -qr "/out/$NAME.zip" "$NAME")
[ -z "${HOST_UID:-}" ] || chown -R "$HOST_UID:$HOST_GID" /out /build/stage /build /vlc-src /build/bootstrap.log 2>/dev/null || true
