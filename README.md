# LJT-Classical

**LJT-Classical** is a music player built for **classical music**. It is a fork of
[VLC](https://www.videolan.org/vlc/) (4.0 development branch) with a media library that
understands how classical music is actually organised: **composer → work → movement →
recording**, with **conductors** and **ensembles** as first-class browsing categories.

It is **not stock VLC**. It is an independent, unofficial fork and is **not affiliated with
or endorsed by VideoLAN**. It keeps VLC's playback engine, so it still plays practically any
audio or video file, but the library and interface are reorganised around classical music.

> Status: early and under active development. Mostly tested on Linux; the Windows build is newer and less tested. Expect rough edges.

## What is different from VLC

- **Classical-aware library.** Reads composer, work, movement name/number, conductor and
  ensemble tags (ID3, Vorbis/FLAC and MP4) and builds a composer → work → recording hierarchy
  in the media library. Titles of the form "Work: Movement" are understood too.
- **Browse by** Composers, Genres, Albums, Artists, Conductors, Ensembles, Tracks and
  Playlists; Music comes first in the sidebar.
- **Works sorted the way musicians expect:** by catalogue number (Op., BWV, K., D., ...),
  with movements ordered by Roman numerals, and works grouped into categories (Symphonies,
  Concertos, Chamber music, Sonatas, Piano & solo, Variations, Orchestral, Vocal, Sacred &
  choral, Opera & ballet).
- **Shuffle by work.** Shuffling the play queue keeps the movements of each work together
  and in order, and shuffles the works. New tracks added to the queue are shuffled in and
  the queue reshuffles on each repeat pass.
- **Play queue and playlist tools:** *Add to a playlist* and *Play / Enqueue* on works,
  categories, composers, conductors and ensembles; a *Clear queue* button; working play
  buttons on playlist thumbnails.
- **A web app for your phone.** The player can serve your library to a browser, so you can browse
  by composer, work, album, artist or genre and play it from your phone, with the same play, queue
  and add-to-playlist menu (see [Web app](#web-app-listen-from-your-phone)).
- **Radio mode.** Pick a station (the whole library, a genre, a composer, a kind of work) and the
  music starts, one work after another, with no playlist to build. It learns from what you
  finish, skip and like, and from the circumstances: the time of day, the day of the week, the
  season, daylight, the church year, public holidays, optionally the weather, and the mood you tell it you are in; and it follows the sitting, leaning a little toward what you have been enjoying. All of this stays on your computer. The only thing that
  uses the internet is the optional weather lookup, which is **off by default**: when you switch
  it on in Preferences > Radio, it sends open-meteo.com the position you entered, rounded to
  about 11 km, and nothing else. To set that position without looking up coordinates, Preferences > Radio has a city picker; its list of cities is inside the program (from [GeoNames](https://www.geonames.org/), CC BY 4.0), so choosing a city asks the internet nothing. The listening history can be exported to and imported from a CSV
  file ([format](doc/radio-history-format.md)). "Why this piece?" explains why the piece that is
  playing is played as often as it is, and lets you set its rating by hand.
- **Its own identity:** name, icons and artwork are LJT-Classical's, and it uses its own
  settings, library and cache folders (`~/.config/ljt-classical`,
  `~/.local/share/ljt-classical`, `~/.cache/ljt-classical`) and its own program and desktop
  file names (`ljt-classical`), so it can sit next to a regular VLC without touching its
  data.

The medialibrary changes live in a companion repository:
[lthieman/medialibrary](https://github.com/lthieman/medialibrary) (branch `classical/main`).
The development branch of this repository is also `classical/main`.

## Install

An **AppImage** for Linux x86_64 (glibc 2.35 or newer) is built by
[GitHub Actions](https://github.com/lthieman/ljt-classical/actions/workflows/appimage.yml) and attached to
[releases](https://github.com/lthieman/ljt-classical/releases) once a release is tagged. Download it, then:

```
chmod +x LJT-Classical-x86_64.AppImage
./LJT-Classical-x86_64.AppImage
```

On Debian, Ubuntu and derivatives you can instead install the **.deb** from the same release page
(apt installs the few system libraries it needs; it installs under `/opt/ljt-classical` and adds a
`ljt-classical` command and menu entry):

```
sudo apt install ./ljt-classical_<version>_amd64.deb
```

Installing the .deb also adds the project's **apt repository** (a signed source in
`/etc/apt/sources.list.d/ljt-classical.list`), so later versions arrive with the usual
`sudo apt update && sudo apt upgrade`. To opt out, delete that file.

If you would rather add the repository first (for example on a machine with no downloaded .deb), or you
installed a version before 0.1.9:

```
sudo install -d -m 0755 /etc/apt/keyrings
sudo curl -fsSL https://lthieman.github.io/ljt-classical/ljt-classical.gpg -o /etc/apt/keyrings/ljt-classical.gpg
echo "deb [signed-by=/etc/apt/keyrings/ljt-classical.gpg] https://lthieman.github.io/ljt-classical stable main" | sudo tee /etc/apt/sources.list.d/ljt-classical.list
sudo apt update
sudo apt install ljt-classical
```

The repository is signed with a dedicated key (fingerprint `2897 B9E4 751E F5C3 5491 3CE0 D1FF B468 3450 8D66`).
It is for 64-bit Intel/AMD systems and keeps the three newest versions.

Requirements and tested distributions are in
[extras/package/appimage/README.md](extras/package/appimage/README.md).

**Windows** (64-bit, Windows 10 or later): download `LJT-Classical-<version>-win64.zip` from the release
page, unpack it anywhere and run `ljt-classical.exe`. Nothing is installed. Settings and library
are kept in `%APPDATA%\ljt-classical`, so updating is just unpacking the new zip (for a fully portable copy,
create an empty folder named `portable` next to the exe). The
download is **not code-signed**, so Windows SmartScreen may warn: choose "More info", then "Run anyway",
and compare the zip with the SHA-256 checksum on the release page if you like.

## Build from source

Needs both repositories side by side:

```
git clone -b classical/main https://github.com/lthieman/ljt-classical.git
git clone -b classical/main https://github.com/lthieman/medialibrary.git
```

- **AppImage in one command** (Podman or Docker): `ljt-classical/extras/package/appimage/build.sh`
- **Windows zip in one command** (Podman or Docker; the first run builds every dependency and takes
  hours): `ljt-classical/extras/package/win32/ljt/build.sh`
- **Private-prefix install, no root needed beyond the prefix:**

```
P=/opt/ljt-classical
meson setup ml-build medialibrary --prefix=$P --libdir=lib --buildtype=release -Dlibvlc=disabled -Dtests=disabled
ninja -C ml-build install
cd ljt-classical && ./bootstrap && mkdir build && cd build
../configure --prefix=$P --enable-medialibrary PKG_CONFIG_PATH=$P/lib/pkgconfig
make -j"$(nproc)" && make install      # then run $P/bin/ljt-classical
```

Qt 6.8 or newer and the usual VLC build dependencies are required; see
[README.VLC.md](README.VLC.md) and the upstream documentation for the full list.

## Web app (listen from your phone)

LJT-Classical can serve your library to a browser on your phone or another computer. It is off
until you turn it on:

1. Open **Preferences, Web**. Press **Generate** for a password and note it down: it is stored only
   as a salted hash, so it cannot be shown again.
2. Tick the address to listen on. The default, this computer only, is not reachable from a phone;
   tick your **VPN** address (for example NetBird) or your local network address.
3. Press **Start web server**. The page shows the address to open on the phone, such as
   `http://100.64.1.2:8090/`. Sign in with the password.

You can browse by composer, work, album, artist and genre, filter the lists, search tracks, play them, and press and
hold (or right-click) for *Play*, *Add to queue* and *Add to playlist*. Creating and filling
playlists from the web app is a separate, off-by-default switch in the same Preferences page.

The connection is **plain HTTP**: use it only on this computer, on a VPN or on a network you trust,
or behind a reverse proxy that adds HTTPS. Do not forward the port to the Internet. More in
[SECURITY.md](SECURITY.md).

## Reporting problems and contributing

Bugs and ideas: [open an issue](https://github.com/lthieman/ljt-classical/issues). Security
problems: please report them privately, as described in [SECURITY.md](SECURITY.md). How to build,
test and send a change: [CONTRIBUTING.md](CONTRIBUTING.md). What changed in each release:
[CHANGELOG.md](CHANGELOG.md).

## Relationship to VLC, license and trademarks

LJT-Classical is built on **VLC media player**, a project of the
[VideoLAN](https://www.videolan.org) community, and keeps its history and copyright notices.
The upstream README is preserved as [README.VLC.md](README.VLC.md); the upstream source is at
<https://code.videolan.org/videolan/vlc>. Changes made here are **not** submitted upstream
unless stated otherwise, so please do not report problems with this fork to VideoLAN.

Licensing is unchanged: the application is released under the **GPLv2 (or later)**
([COPYING](COPYING)) and libVLC under the **LGPLv2 (or later)** ([COPYING.LIB](COPYING.LIB)).
The Windows build is made with VideoLAN's default dependency set, which includes GPLv3 libraries, so
that binary is distributed under the **GPLv3 (or later)**.
"VLC" and the VLC cone are trademarks of VideoLAN; LJT-Classical does not use the cone.
