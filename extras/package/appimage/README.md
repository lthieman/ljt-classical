# LJT-Classical AppImage (Linux x86_64)

Built inside an Ubuntu 22.04 container (glibc 2.35, Qt 6.8.3 from download.qt.io)
so the result runs on distros at least that new. Requires Podman or Docker.

```
cd extras/package/appimage
podman build -t ljt-classical-build -f Containerfile .
WORK=~/ljt-work; mkdir -p $WORK/prefix $WORK/out $WORK/tools
# put linuxdeploy, linuxdeploy-plugin-qt and appimagetool (x86_64 AppImages) in $WORK/tools
cp container-*.sh $WORK/
# 1. build + install medialibrary and VLC into $WORK/prefix (= /opt/ljt-classical)
podman run --rm -v <vlc-repo>:/src/vlc:ro -v <medialibrary-repo>:/src/medialibrary:ro \
  -v $WORK:/work:Z -v $WORK/prefix:/opt/ljt-classical:Z ljt-classical-build sh /work/container-build-install.sh
# (the script's install step leaves the prefix in the container; re-run
#  `ninja -C /work/ml-build install; make -C /work/vlc-build install` with the prefix mounted)
# 2. pack the AppImage into $WORK/out
podman run --rm -v $WORK:/work:Z -v $WORK/prefix:/opt/ljt-classical:Z \
  -v <vlc-repo>/extras/package/appimage:/work/vlc-src/extras/package/appimage:ro,Z \
  ljt-classical-build sh /work/container-make-appimage.sh
```
Smoke-tested in a bare ubuntu:22.04 + desktop libs: Qt UI starts, medialibrary initialises.
