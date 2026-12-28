# Date.prototype.toString printed the C library's abbreviation, and Chromium's names are not the abbreviations lengthened

**Finding 1377** (row 52,
`docs/tasks/a-local-date-wall-clock-the-zone-skips-or-repeats-takes-the.md`).
The parenthetical at the end of every local `Date.prototype.toString` —
`(EST)`, `(CEST)`, `(LMT)`, `(+01)` — came straight from `tm_zone`. Chromium
prints the long name ICU derives from CLDR: `(Eastern Daylight Time)`,
`(Central European Summer Time)`, `(Western European Summer Time)`. The
engine's own comment in `local_zone_name` had said a zone-name table was
needed; Phase 1377 builds it.

## The measurement

Fourteen zones × January and July of fifteen years from 1800 to 2026, asked
of the engine, Node v22 and Chromium 158 (`probe1377/zones.js`,
`probe1377/names3.js` through `tools/watch/chrome.sh`):

- offsets and the `GMT±` field — **identical between engine and Chromium on
  all 42 swept lines**, sub-minute LMT included (Paris -9.35, New York
  296.033, Kolkata -353.466, Jerusalem -140.9). The row's residual "no
  historical sub-minute offsets" is **stale**: the system's IANA data already
  carries them and `local_offset_ms` already prints them;
- names — **13 of 42 lines differ, all of them the name**.

## What the names actually are

Chromium's name is not the abbreviation spelled out, and not a lookup keyed
to the transitions alone:

1. **The seasonal rule is projected across all history.** Paris is
   "Central European Summer Time" on 1800-07-01 and New York is "Eastern
   Daylight Time" on 1800-07-01 — in years with no daylight saving at all —
   and the flips sit where the projected rule puts them (Paris spring 1891
   bisects to 1891-03-29 01:00:01 UTC, the last Sunday of March; the 2026
   flip is 2026-03-29 01:00:21). A name table keyed only to TZif
   transitions therefore changes name at every transition and never in
   between, which is twice a year wrong for every seasonal zone.
2. **Era names are CLDR metazone names, not the offset.** Africa/Casablanca
   prints "Western European Standard Time" in its LMT era and
   "Western European Summer Time" in +01 eras; Europe/Dublin winters are
   "Greenwich Mean Time" while its summers are "Irish Standard Time".
3. **The references split.** Node answers `GMT+01:00` for Casablanca where
   Chromium answers the long name — so only Chromium can be the oracle, and
   is.

## What the fix had to be

Own name data: per zone id, the name at every second the name can change,
recorded from Chromium (`tools/gen_zone_names.py`, one browser run per zone
with `TZ` set, month-first sampling 1800–2066 with each change bisected to
the second), generated into `include/litebird/js/ZoneNameTables.hpp`
(599 zones, 99,269 segments). The engine resolves its zone id from `TZ` or
the `/etc/localtime` symlink, binary-searches the segments, and keeps the
old `tm_zone` path as the fallback for a zone outside the table. Offsets
stay with the C library — they measured Chromium-equal everywhere — and
`BuiltinsIntl.cpp`'s `timeZoneName` was not touched.

Pinned by `tests/suites/1377-date-tostring-prints-the-long-zone-name.cpp`
(212 Chromium-recorded checks, red before the table, green after).
