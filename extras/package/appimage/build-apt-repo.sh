#!/bin/sh
# Builds a signed apt repository (flat, one suite "stable", amd64) from .deb files.
#
#   build-apt-repo.sh OUT_DIR DEB_DIR     (GPG_KEY = id or fingerprint of the signing key in the gpg keyring)
#
# OUT_DIR is what gets published (GitHub Pages in CI). Needs apt-utils (apt-ftparchive) and gpg.
set -eu
OUT=$1; DEBS=$2
: "${GPG_KEY:?set GPG_KEY to the signing key id}"
BASE_URL=${BASE_URL:-https://lthieman.github.io/ljt-classical}

rm -rf "$OUT"
mkdir -p "$OUT/pool/main/l/ljt-classical" "$OUT/dists/stable/main/binary-amd64"
cp "$DEBS"/ljt-classical_*_amd64.deb "$OUT/pool/main/l/ljt-classical/"
cd "$OUT"

apt-ftparchive packages pool > dists/stable/main/binary-amd64/Packages
gzip -9kn dists/stable/main/binary-amd64/Packages
xz -9k dists/stable/main/binary-amd64/Packages
apt-ftparchive \
    -o APT::FTPArchive::Release::Origin="LJT-Classical" \
    -o APT::FTPArchive::Release::Label="LJT-Classical" \
    -o APT::FTPArchive::Release::Suite=stable \
    -o APT::FTPArchive::Release::Codename=stable \
    -o APT::FTPArchive::Release::Architectures=amd64 \
    -o APT::FTPArchive::Release::Components=main \
    -o APT::FTPArchive::Release::Description="LJT-Classical, a classical music player based on VLC" \
    release dists/stable > dists/stable/Release

gpg --batch --yes --local-user "$GPG_KEY" --clearsign -o dists/stable/InRelease dists/stable/Release
gpg --batch --yes --local-user "$GPG_KEY" -abs -o dists/stable/Release.gpg dists/stable/Release
gpg --export "$GPG_KEY" > ljt-classical.gpg            # binary keyring, for signed-by=
gpg --armor --export "$GPG_KEY" > ljt-classical.asc

cat > index.html <<EOF
<!DOCTYPE html>
<meta charset="utf-8"><title>LJT-Classical apt repository</title>
<h1>LJT-Classical apt repository</h1>
<p>For Debian, Ubuntu and derivatives (64-bit Intel/AMD). Add it once:</p>
<pre>sudo install -d -m 0755 /etc/apt/keyrings
sudo curl -fsSL $BASE_URL/ljt-classical.gpg -o /etc/apt/keyrings/ljt-classical.gpg
echo "deb [signed-by=/etc/apt/keyrings/ljt-classical.gpg] $BASE_URL stable main" | sudo tee /etc/apt/sources.list.d/ljt-classical.list
sudo apt update
sudo apt install ljt-classical</pre>
<p>After that, <code>sudo apt upgrade</code> brings new versions. Installing the .deb from the release page sets this up for you.
Source and releases: <a href="https://github.com/lthieman/ljt-classical">github.com/lthieman/ljt-classical</a>.</p>
EOF
find . -type f | sort
