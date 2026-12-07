# LJT-Classical AppImage (Linux x86_64)

Built inside an Ubuntu 22.04 container (glibc 2.35, Qt 6.8.3 from download.qt.io)
so the result runs on distros at least that new. Requires Podman or Docker.

```
extras/package/appimage/build.sh        # -> ./ljt-classical-build/out/LJT-Classical-x86_64.AppImage
```
`build.sh` builds the container image, downloads linuxdeploy/appimagetool, then
`container-build.sh` (inside the container) builds the medialibrary and VLC from
the *committed* HEAD of both repos, installs to /opt/ljt-classical and packs the
AppImage. Env: `WORK` (build dir), `MEDIALIBRARY_DIR` (default ../medialibrary),
`CONTAINER_ENGINE` (podman or docker). Later runs are incremental.

Smoke-tested in a bare ubuntu:22.04 + desktop libs: Qt UI starts, medialibrary initialises.
