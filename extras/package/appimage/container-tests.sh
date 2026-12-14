#!/bin/sh
# Runs INSIDE the build container (started by run-tests.sh): builds the medialibrary
# with its tests and VLC with its test suite, then runs both. Exit status is non-zero
# if any test fails.
set -eu
P=/opt/ljt-classical-test
cd /work

# Work on committed state of the two repos, like container-build.sh.
sync_repo() { # name
    if [ -d "$1-src/.git" ]; then
        git -C "$1-src" fetch -q "/src/$1" HEAD && git -C "$1-src" reset -q --hard FETCH_HEAD
    else
        git clone -q --depth 1 "file:///src/$1" "$1-src"
    fi
}
sync_repo medialibrary
sync_repo vlc

echo "== medialibrary: build and test"
[ -d ml-test-build ] || meson setup ml-test-build medialibrary-src --prefix=$P --libdir=lib \
    --buildtype=debugoptimized -Dlibvlc=disabled -Dtests=enabled
ninja -C ml-test-build
status=0
meson test -C ml-test-build --print-errorlogs || status=1
ninja -C ml-test-build install

echo "== VLC: build and test"
if [ ! -f vlc-test-build/Makefile ]; then
    (cd vlc-src && ./bootstrap)
    mkdir -p vlc-test-build && cd vlc-test-build
    ../vlc-src/configure --prefix=$P --enable-medialibrary --enable-update-check \
        LDFLAGS="${LDFLAGS:-} -Wl,-z,relro -Wl,-z,now" \
        PKG_CONFIG_PATH=$P/lib/pkgconfig:$PKG_CONFIG_PATH
    cd ..
fi
make -C vlc-test-build -j"$(nproc)"
make -C vlc-test-build/test -j"$(nproc)" check || status=1

# Show why a test failed (automake keeps the details in the .log files).
for f in vlc-test-build/test/test-suite.log; do
    [ -f "$f" ] && grep -E '^# (TOTAL|PASS|SKIP|XFAIL|FAIL|XPASS|ERROR)' "$f"
done
exit $status
