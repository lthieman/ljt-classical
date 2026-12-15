# Changelog

Notable changes in each release of LJT-Classical. Releases and downloads:
<https://github.com/lthieman/ljt-classical/releases>. (The changelog of upstream VLC is in
[NEWS](NEWS).)

## Unreleased

Fixes
- The Windows zip contains this change list (`CHANGELOG.txt`) instead of the unrelated upstream VLC
  `NEWS.txt`. The zip has a single `README.txt` (the Windows instructions) instead of that and
  `README-WINDOWS.txt`.

## 0.1.17 - 2026-12-15

Fixes
- Windows: the plugin cache is kept in `%APPDATA%\ljt-classical` instead of the program folder.
  Windows Controlled Folder Access blocked writing it when the zip was unpacked under Documents
  and showed a security alert at every start. One cache file per program folder; the cache of a
  program folder that has been deleted is removed automatically.

## 0.1.16 - 2026-12-14

Fixes
- Windows: the media library dropped every folder you added (0.1.15 only). Removing the SAT>IP
  plugin from the package was the trigger; it is back. Why the library depends on it is not
  understood yet.
- The plugin cache (`plugins.dat`) is rewritten only when a plugin loaded that it did not hold,
  not at every start because some plugin cannot load.
- The Windows zip no longer includes the SRT, x265 and GME plugins, which could never load there
  (a library they need is not shipped) and slowed every start.

## 0.1.15 - 2026-12-13

Security
- The web server stores its password only as a salted PBKDF2 hash. A password typed in
  Preferences is converted, and removed from the settings, when the server starts or the app
  launches; Preferences shows "A password is set" instead of the password.
- A client address that gets the web password wrong eight times in ten minutes is refused for five
  minutes. Only one password check runs at a time.
- The web server sends Content-Security-Policy, X-Frame-Options, Referrer-Policy,
  Cross-Origin-Resource-Policy and Permissions-Policy headers, and marks the sign-in cookie
  `Secure` behind a TLS proxy that sends `X-Forwarded-Proto: https`.
- The packages no longer include modules and scripts that are dead, insecure or unrelated to
  music: the `rc` remote-control interface, the HTTP streaming output, the Last.fm scrobbler (its
  protocol was retired and it sent a password hash over plain HTTP), the add-ons store, the Lua
  telnet and cli interfaces, `ytdl`, MMS, gopher and other legacy inputs, and Lua scripts for sites
  that no longer work. The Last.fm option in Preferences and the Add-ons Manager tab are no longer
  shown. The full list is `extras/package/ljt-excluded.txt`.
- Linux builds are linked with full RELRO (`-z relro -z now`).
- Cover-art lookups (MusicBrainz, Cover Art Archive, Amazon) use HTTPS instead of plain HTTP.
- CI actions are pinned to commit SHAs and the build container images to digests.

Fixes and housekeeping
- VLC now writes its plugin cache (`plugins.dat`) after a start that had to load plugins the cache
  did not cover. The Windows zip ships no cache, so every launch used to load all ~380 plugin
  DLLs and Windows Defender's cloud scan could stall later launches. The first launch after
  unzipping still loads everything; later ones should be fast if the folder is writable.
- The meson build works again (it lacked the LJT version macros) and is built in CI.
- Finished retiring the old Lua web remote: its leftover module and options are gone, and the
  translation file list matches the tree again.
- The web server and the Preferences page are now listed for translation.
- Continuous integration now runs the media-library and VLC test suites and the web server checks
  on every push, pull request and tag.
- Added SECURITY.md, CONTRIBUTING.md and licence headers on the web app files.

## 0.1.14 - 2026-12-13

- Web app: right-click (desktop) or press-and-hold (phone) opens a menu with Play, Add to queue and
  Add to playlist on tracks, albums, artists, genres, composers, works and the category headings.
- Web app: create a playlist or add to one. Off by default; switch it on with "Let the web app
  create playlists and add tracks to them" in Preferences, Web.

## 0.1.13 - 2026-12-12

- Preferences, Web: Start, Restart and Stop buttons (no need to restart the app), and several
  listen addresses at once.
- First good Windows build since 0.1.9 (see the note below).

## 0.1.9 to 0.1.12 - 2026-12-12

- 0.1.9: the web server and phone web app (browse the library and stream it), with Preferences, Web.
- 0.1.10: the old Lua web remote was retired; player-bar controls in the web app.
- 0.1.11 and 0.1.12: sign-in page, player-bar controls and labels.
- **0.1.10 to 0.1.12 have broken Windows packaging, and 0.1.12 has no downloads at all.** Use 0.1.13
  or later.

## 0.1.8 - 2026-12-10

- apt repository for Debian and Ubuntu: installing the .deb adds a signed source, so later versions
  arrive with `apt upgrade`.

## 0.1.7 - 2026-12-10

- Windows: settings and library live in `%APPDATA%\ljt-classical`, so updating means unpacking the
  new zip. Portable mode is opt-in (an empty `portable` folder next to the exe).

## 0.1.6 - 2026-12-10

- Windows portable zip.
- Update check against this project's GitHub releases.

## 0.1.5 - 2026-12-09

- A composer's works open grouped by category (Symphonies, Concertos, ...) by default.

## 0.1.4 - 2026-12-08

- The .deb no longer clashes with the distribution's own `vlc` package; dark mode; LJT-Classical
  text in the interface.

## 0.1.2 and 0.1.0 - 2026-12-07

- 0.1.0: first public release (Linux x86_64 AppImage).

0.1.1 and 0.1.3 were withdrawn (0.1.3's .deb clashed with the distribution's `vlc` package files).
