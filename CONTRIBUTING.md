# Contributing

LJT-Classical is a fork of VLC's 4.0 development branch for classical music. The
application is in this repository; the media library is in
[lthieman/medialibrary](https://github.com/lthieman/medialibrary). The development branch of
both is `classical/main`.

## Reporting problems

- **Security problems:** do not open an issue; follow [SECURITY.md](SECURITY.md).
- **Bugs and ideas:** open an issue at <https://github.com/lthieman/ljt-classical/issues>.
  Please give the version, your operating system, how you installed it (AppImage, .deb,
  Windows zip) and what you expected to happen. For problems with how music is **grouped**
  (works under "other tracks", wrong composer, movements out of order), say what the file's
  tags contain: composer, work, movement name and number, album, title. Most such problems
  are tagging, and the tags show which.
- Please do not report problems with this fork to VideoLAN.

## Building and testing

Build instructions are in the [README](README.md). Before you send a change:

```
sh test/check_POTFILES.sh                      # translation file list matches the tree
extras/package/appimage/run-tests.sh           # medialibrary and VLC test suites, in the packaging
                                               # container (Podman or Docker; slow the first time)
extras/package/appimage/build.sh               # the AppImage, then:
python3 -I extras/package/appimage/test-ljtweb.py <extracted AppDir>   # web server checks
```

The same checks run on GitHub for every push to `classical/main`, every pull request and every
tag. A failing check means the change needs another look before it is released.

## Conventions

- **Follow the style of the file you are in.** This is VLC's code base; do not reformat code
  you are not changing.
- **Keep fork changes easy to merge.** Upstream VLC is merged in regularly (a monthly
  workflow opens an issue when upstream is ahead). Prefer new files over edits to upstream
  files, and keep edits to upstream files small.
- **New source files** go into both `Makefile.am` and `meson.build`. A file with strings the
  user sees goes into `po/POTFILES.in` (the test above checks it).
- **Plugins and Lua scripts the packages leave out** are listed in
  `extras/package/ljt-excluded.txt`. If you add a feature that needs one, remove it from
  that list; if you find a dead or risky one, add it.
- **The web server is exposed to a network**, so changes to `modules/control/ljtweb.c` need a
  test in `extras/package/appimage/test-ljtweb.py` where they touch sign-in, sessions, headers
  or anything that changes state. Everything the server sends to the page must be put on it
  as text, never as HTML.
- **Commit messages:** a short imperative subject, then a paragraph on why the change is
  needed and anything that was verified or left undone.
- **The application and the media library are released together, but built differently.** The
  Linux builds (AppImage, .deb, tests) check out the head of `classical/main` of the media
  library. The Windows build uses a fixed commit named in `contrib/src/medialibrary/rules.mak`,
  with the checksum of its archive in `contrib/src/medialibrary/SHA512SUMS`. When the application
  starts using something new from the media library, push the media library first, then change
  that commit and the checksum (`sha512sum` of
  `https://github.com/lthieman/medialibrary/archive/<commit>.tar.gz`) in the same change as the
  application code. Nothing on Linux notices if you forget: Windows fails to compile, hours into
  its build. A check on release tags catches a stale pin.
- **Tests that copy a C structure** (`extras/package/appimage/test-radio.py` describes
  `vlc_ml_station_t` and the play event structure by hand) must be changed with the structure.
- **Release notes:** add a line to [CHANGELOG.md](CHANGELOG.md) under "Unreleased" for
  anything a user would notice.

## Releasing

1. The media library is pushed and its tests pass; the application's pin for Windows
   (`contrib/src/medialibrary/rules.mak` and `SHA512SUMS`) names its head.
2. `LJT_VERSION` in `configure.ac` is raised, and "Unreleased" in [CHANGELOG.md](CHANGELOG.md)
   becomes the new version with its date.
3. The committed head builds and runs locally (`extras/package/appimage/build.sh`; use a fresh
   `WORK` folder if the previous AppImage is still open).
4. Tag `vX.Y.Z` and push it. The AppImage, .deb and apt repository take about 15 minutes; the
   Windows zip about two hours, and Windows is the only platform not built locally, so watch it.
5. If a build fails after the tag is pushed and no release exists yet, fix it and move the tag to
   the fixed commit (`git tag -f -a vX.Y.Z`, `git push --force origin vX.Y.Z`). If a release
   exists, use the next version instead.

## Licence

By contributing you agree that your changes are released under the licence of the file you
change: GPLv2 or later for the application, LGPLv2.1 or later for libVLC and for the web
server and web app (see the header of each file and [COPYING](COPYING), [COPYING.LIB](COPYING.LIB)).
