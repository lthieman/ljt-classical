# LJT-Classical AppImage and .deb (Linux x86_64)

Built inside an Ubuntu 22.04 container (glibc 2.35, Qt 6.8.3 from download.qt.io)
so the result runs on distros at least that new. Requires Podman or Docker.

```
extras/package/appimage/build.sh        # -> ../ljt-classical-build/out/ (next to your checkout): the AppImage and the .deb
```
`build.sh` builds the container image, downloads linuxdeploy/appimagetool, then
`container-build.sh` (inside the container) builds the medialibrary and VLC from
the *committed* HEAD of both repos, installs to /opt/ljt-classical and packs the
AppImage. Env: `WORK` (build dir, default `ljt-classical-build` next to the checkout; keep it between runs, it holds the build cache), `MEDIALIBRARY_DIR` (default ../medialibrary),
`CONTAINER_ENGINE` (podman or docker). Later runs are incremental.

Smoke-tested in a bare ubuntu:22.04 + desktop libs: Qt UI starts, medialibrary initialises.

## Requirements on the user's system
Linux x86_64, glibc >= 2.35 (Ubuntu 22.04, Debian 12, Fedora 36, ... or newer), a
desktop session (X11, XWayland or Wayland). Libraries the AppImage deliberately does
*not* bundle (they must match the system's graphics stack) are present on any normal
desktop install: libX11, libxcb, libGL/libEGL + GPU drivers, libdrm, fontconfig,
freetype, harfbuzz, fribidi, libasound, libwayland-client. Everything else, including
Qt 6.8, ffmpeg and libxcb-cursor, is inside the image.
Run it with `chmod +x LJT-Classical-x86_64.AppImage && ./LJT-Classical-x86_64.AppImage`
(needs FUSE 2; without it use `--appimage-extract-and-run`). It keeps its settings in
`~/.config/ljt-classical`, `~/.local/share/ljt-classical` and `~/.cache/ljt-classical`,
separate from any installed VLC.

Tested: Ubuntu 22.04 (X11 and pure Wayland), Fedora (X11), Arch (X11), in containers
with software rendering and a dummy audio device.

Re-test on several distros with `extras/package/appimage/test-distros.sh <AppImage>`
(podman/docker + a graphical session; installs only the host libraries listed above).

## The .deb
`build.sh` also produces `out/ljt-classical_<version>_amd64.deb` (`build-deb.sh`, run inside the
container from the finished AppDir). It is self-contained like the AppImage: the app and its bundled
Qt/VLC libraries are installed in `/opt/ljt-classical`, `/usr/bin/ljt-classical` launches it, and
the desktop file, icons and AppStream data go to `/usr/share`. Only the basic desktop libraries listed
above are declared as `Depends`, so apt pulls them in. The version comes from `LJT_VERSION` in
`configure.ac`. Test with `extras/package/appimage/test-deb.sh <deb>` (clean Ubuntu 22.04, Ubuntu 24.04
and Debian 12 containers; installs the .deb with apt, then the same start-up checks as above).
Tested on those three; install, run and `apt remove` verified.
