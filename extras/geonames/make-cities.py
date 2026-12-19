#!/usr/bin/env python3
"""Make modules/gui/qt/data/cities.tsv, the city list behind the city picker
in Preferences > Radio, from GeoNames' cities15000.txt
(https://download.geonames.org/export/dump/cities15000.zip, CC BY 4.0).

usage: make-cities.py cities15000.txt > cities.tsv

Each line: name, plain-ASCII name (empty when the same), ISO country code,
state code (United States only, else empty), latitude, longitude.
Tab separated, sorted by name.
"""
import sys

rows = set()
with open(sys.argv[1], encoding="utf-8") as f:
    for line in f:
        c = line.rstrip("\n").split("\t")
        name, ascii_name, lat, lon, cc, admin1 = c[1], c[2], c[4], c[5], c[8], c[10]
        state = admin1 if cc == "US" else ""
        plain = "" if ascii_name == name else ascii_name
        rows.add((name, plain, cc, state, "%.2f" % float(lat), "%.2f" % float(lon)))
for r in sorted(rows):
    print("\t".join(r))
