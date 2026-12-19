# Changelog

Notable changes in each release of LJT-Classical. Releases and downloads:
<https://github.com/lthieman/ljt-classical/releases>. (The changelog of upstream VLC is in
[NEWS](NEWS).)

## 0.1.22 - 2026-12-19

New: a city picker for the position
- Preferences > Radio > Position and weather has a "Find your city" box: type a name (accents are
  optional) and choose one of about 34,000 cities with 15,000 or more people; it fills in the latitude
  and longitude. The list is inside the program (from GeoNames, CC BY 4.0, made by
  extras/geonames/make-cities.py), so nothing is looked up on the internet. The number boxes still work.

New: the radio learns from more of the moment, and from the sitting
- Daylight: night, dawn, day or dusk where you are, worked out on your computer from the date and the
  position you enter under Preferences > Radio (the same position as for the weather; it is not sent
  anywhere unless you also switch the weather lookup on). It works alongside the time of day.
- The church year: Advent, Christmas, Lent, Holy Week and Eastertide, worked out from the calendar.
- Public holidays: those of the United States, Canada, the United Kingdom, Germany, France or Australia,
  as you choose under Preferences > Radio; none by default.
- These are worked out from the time of each play, so the history you already have counts at once.
- The sitting: what the last pieces you listened to (within the last hour and a half) did to the odds of the
  next. Leaning toward what you have been enjoying is the default; the other choices are off, or to vary,
  away from what keeps coming. It never changes the odds by more than half again.
- Each of them has its switch under Preferences > Radio, and "Why this piece?" names them when they count.

New: tell the radio your mood
- The Radio page (desktop and web app) has mood buttons: Calm, Cheerful, Wistful, Dramatic, Energetic and
  Focus. Choose one and the radio notes, as it does for the time of day or the weather, which composers
  and genres you finish or skip in that mood, and leans toward what you enjoy then. Choose it again to
  switch it off. A mood lapses by itself after about three hours, so a forgotten one doesn't skew
  later listening. It is optional, and can be switched off under Preferences > Radio.
- The play history remembers the mood (database model 52: an existing library is upgraded, and a copy
  of the old database is kept first). The exported CSV has a new `mood` column; older files still import.

Changed: the web app's Radio page
- Like the desktop app, the web app has a "Manage stations" button instead of the add-station form on
  the page. It opens a sheet that lists the stations you added, with Remove, and the form to add one.
- Removing the station that is playing now ends the radio, as on the desktop: the pieces already in the
  queue play out and no more are added. Before, the web radio went on asking for pieces from it.

## 0.1.21 - 2026-12-18

This release contains everything that was meant for 0.1.20, which was tagged but not released: its
automatic tests failed on the build machine, which cannot scan folders of music.

New: "Why this piece?"
- A button in the Radio tab (desktop) and next to the radio controls (web app) tells why the piece
  that is playing is played as often as it is: the recording's score, what each circumstance
  (time of day, weekday or weekend, season, weather, device) contributes and the evidence for it,
  how much more or less likely it is than an average piece, and its history. The rating of the
  recording can be set by hand from the same window.

Changed: the Radio page
- The form for adding stations is now in a "Manage stations" window, opened from a button on the Radio
  page. The same window lists the stations you added, with a Remove button each.

Web app
- Swiping up on the mini player bar opens the player, like tapping it.
- The composer of a work is passed to the phone's media session as the album, so a car's display can
  show it (a car shows only title, artist and album over Bluetooth). Music without a composer is unchanged.

## 0.1.19 - 2026-12-16

New: the radio learns from the circumstances
- The radio notices when you enjoy what: it compares how often a composer or genre is finished
  rather than skipped at this time of day, on this kind of day (weekday or weekend), in this
  season, in this weather and temperature, and on this device (desktop or phone), with how often
  it is finished at all, and plays what suits the moment a little more often. Little data counts
  for little, and the effect never goes beyond half or double the odds.
- Preferences > Radio: how much the circumstances count (0 switches it off), a switch for each
  circumstance, and a southern-hemisphere switch that reverses the seasons.
- Optional weather lookup, **off by default** (Preferences > Radio > Weather). When it is on, the
  computer asks open-meteo.com for the weather about every half hour while the radio plays, and
  sends only the position you entered, rounded to about 11 km. Nothing else uses the internet.
- The history now remembers the weather, the temperature band and the device with each play
  (database model 51; the existing history is kept and the upgrade keeps a backup copy, as before).
- Fixed: the radio could play the track that had just played again when everything else had been
  played recently.

New: export the listening history
- Preferences > Radio > History > "Export the history...": saves every play, skip, thumb and
  rating, with the time, station, titles and circumstances, as a CSV spreadsheet file (opens in
  any spreadsheet program). The history is stored in the media library database, never in your
  music files, so this gives you a copy that is independent of it.
- "Import a history..." reads such a file back, for example after rebuilding the library or on
  another computer. Events already in the history are skipped, so importing a file twice changes
  nothing. Recordings, works and stations are found again by their names (works also by composer),
  and only when exactly one matches; otherwise the event is still kept, with its titles, but
  without a link, so it does not yet influence the radio.
- The file format is described in [doc/radio-history-format.md](doc/radio-history-format.md).

Fixed
- Preferences: the "Reset Preferences" button at the bottom of the window left the old values on
  the pages, and Save then wrote them back, undoing the reset. It now closes the dialog and offers
  the restart.

Changed
- The Radio preferences page has its own icon.

## 0.1.18 - 2026-12-15

New: radio mode
- Pick a station and the music starts, one work after another, with no playlist to build. The
  station "Surprise me" plays the whole library; you can add stations for a genre, a composer, a
  kind of work (symphonies, concertos, ...) or a mix, and remove them again. Tracks that belong to
  no work are played as pieces of their own.
- The radio learns what you like. A piece you finish or give a thumbs up is played more often; one
  you skip early, skip in the middle or give a thumbs down is played less. "Another recording" plays
  a different recording of the same work. A piece is not repeated soon, and consecutive pieces avoid
  the same composer.
- Desktop: a Radio page in the Music view (station cards with description, pieces and plays), and
  three control-bar buttons (Not for me, Another recording, Like) that you can add in the toolbar
  editor. The default Audioplayer and Miniplayer layouts of new setups include them.
- Phone web app: a Radio tab with the same stations, the thumbs and "another recording" buttons, and
  a form to add and remove stations. Adding and removing stations is covered by the setting that
  allows playlist changes, now called "Let the web app change playlists and radio stations" (off by
  default).
- Everything you do is kept as a history in the media library (database model 50, upgraded
  automatically on first start; an older LJT-Classical cannot open the upgraded database).

Web app
- A track without an artist now shows its composer as the artist in the phone's media controls (and
  so on a car's display over Bluetooth).
- The next track is downloaded into the phone's memory while the current one plays, so a weak
  connection does not make the change between tracks stumble. It costs the data of the next track
  if you skip it.
- A track without a cover shows the application icon instead of a broken image.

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
