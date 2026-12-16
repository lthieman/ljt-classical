# Security policy

## Reporting a vulnerability

Please report security problems **privately**, not in a public issue:

1. Open <https://github.com/lthieman/ljt-classical/security/advisories/new>
   (or the repository's **Security** tab, then **Report a vulnerability**).
2. Say which version you tested (Help, About, or the file name you downloaded), your
   operating system, how you installed it, and the steps that show the problem.

Reports are read and handled on a best-effort basis; this is a small volunteer project
with no guaranteed response time and no bounty. Please give a reasonable time to fix a
problem before you publish it. If you would like to be credited in the release notes, say so.

## What is covered

This policy is about the parts that are specific to LJT-Classical:

- the **web server and the phone web app** (`modules/control/ljtweb.c`, `share/ljtweb/`),
  including sign-in, sessions and the playlist-changing requests;
- the **update check**, the **Windows zip**, the **AppImage and .deb**, and the **apt
  repository** (signing, packaging scripts, GitHub workflows);
- the classical media-library code in the companion
  [medialibrary](https://github.com/lthieman/medialibrary) repository.

Problems in **VLC itself** (the player, codecs, demuxers) or in a library it uses are
upstream's to fix: please report them to [VideoLAN](https://www.videolan.org/security/)
or to that library's maintainers. If a problem is made worse by something this fork
changed, or this fork ships a version that is still vulnerable, please tell us as well.

## Supported versions

Only the **latest release** receives fixes. Releases are listed at
<https://github.com/lthieman/ljt-classical/releases>.

## Using the web server safely

The web server is **off by default**. When you turn it on:

- It speaks plain **HTTP, without encryption**, so the password and everything you play
  can be read by anyone on the network path. Listen only on this computer or on a private
  network you trust, such as a VPN (for example NetBird). If you need it on the Internet,
  put a reverse proxy with HTTPS in front of it; if the proxy sends
  `X-Forwarded-Proto: https`, the sign-in cookie is marked `Secure`.
- Use a **long password** (Preferences, Web, "Generate"). It is stored only as a salted
  PBKDF2 hash, so it cannot be shown again; a client address that gets it wrong eight
  times in ten minutes is refused for five minutes.
- Leave **"Let the web app change playlists and radio stations"** off unless you need it. With it
  off, the web app can only browse and play (and tell the radio what you listened to).
- Do not forward the port from your router to the Internet.

## Verifying downloads

Each release lists SHA-256 checksums (`SHA256SUMS`). The apt repository at
<https://lthieman.github.io/ljt-classical> is signed with the key whose fingerprint is
given in the [README](README.md). The Windows zip is **not code-signed**.
