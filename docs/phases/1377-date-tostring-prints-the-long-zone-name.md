# Date.prototype.toString prints the long zone name from a table of the engine's own

**Phase 1377** works row 52's open list
(`docs/tasks/a-local-date-wall-clock-the-zone-skips-or-repeats-takes-the.md`):
the one thing the row's Note still called wrong in formatting — "formatting
still prints the C abbreviation". The offsets beside that abbreviation had
already been measured equal to Chromium's on every sampled instant, sub-minute
LMT included, so this phase takes the name and nothing else.

## What was wrong

`local_zone_name` in `src/js/BuiltinsDate.cpp` returned `tm_zone`: `LMT`,
`PMT`, `WET`, `CET`, `CEST`, `EST`/`EDT`, `IST`, `MMT`, `DMT`, `+00`, `+01`,
`+1030`, `+11` — and the comment above it said, honestly, that a zone-name
table was needed and only UTC and GMT could be matched without one. Chromium
prints the long name ICU derives from CLDR: "Central European Summer Time",
"Eastern Daylight Time", "India Standard Time".

Measured before the fix, fourteen zones (UTC, Europe/Paris, Europe/Dublin,
Europe/Lisbon, America/New_York, America/Sao_Paulo, America/Santiago,
Africa/Casablanca, Asia/Kolkata, Asia/Jerusalem, Australia/Lord_Howe,
Pacific/Chatham, Asia/Tehran, Australia/Sydney) at January and July of 1800,
1850, 1880, 1900, 1912, 1930, 1950, 1965, 1970, 1980, 1990, 2000, 2010, 2020
and 2026, three ways through the engine, Node v22 and Chromium 158:

- **offsets and the `GMT±` field: identical everywhere**, engine and
  Chromium, sub-minute LMT included (Paris 1800 = -9.35, New York 1800 =
  296.033, Kolkata = -353.466, Jerusalem = -140.9) — the row's sub-claim "no
  historical sub-minute offsets" measures **stale**;
- **the name: 13 of 42 lines differ, every one of them a name** — and the
  name was the whole of the gap.

Two things the sampling taught, both now pinned in the suite:

1. **Chromium projects a zone's seasonal rule across its whole history.**
   Paris is "Central European Summer Time" on 1800-07-01 and New York is
   "Eastern Daylight Time" on 1800-07-01 — years in which neither zone had
   any daylight saving — and the flips land where the projected rule puts
   them (Paris spring 1891 = 1891-03-29 01:00 UTC, the last Sunday of
   March). A table keyed only to TZif transitions therefore misses half the
   names: the era between two transitions changes name twice a year.
2. **The references split on some names.** Node answers `GMT+01:00` for
   Africa/Casablanca where Chromium answers "Western European Standard Time"
   (and "…Summer Time" in a +01 era), so Chromium alone is the oracle.

## What changed

- **`tools/gen_zone_names.py`** — the generator. For every zone file under
  `/usr/share/zoneinfo` (599 of them, links keyed by their own name) it asks
  Chromium, through `tools/watch/chrome.sh` with `TZ` set, what
  `Date.prototype.toString` prints at the first of every month from 1800 to
  2066, bisects each change to the second it happens, and writes the answer
  as packed `(year, name-id, second-of-year)` segments. One browser run per
  zone; the four zones a run fails on are retried and merged (the tool has a
  `--zones` mode for that). Provenance — tzdata version, Chromium version,
  date — goes in the header, which says how to regenerate.
- **`include/litebird/js/ZoneNameTables.hpp`** — the generated table:
  **599 zones, 99,269 segments, 1.93 MB**, names interned. Sizes of the
  repo's own generated tables (0.5–0.9 MB) are the yardstick; the packed
  segment is what keeps it in that league.
- **`src/js/BuiltinsDate.cpp`** — `find_zone` (binary search of the table's
  sorted zone ids), `current_zone_id` (the `TZ` environment as written, with
  a leading `:` or a `/usr/share/zoneinfo/` prefix stripped, else the
  `/etc/localtime` symlink; re-resolved whenever `TZ` changes, which the
  suites rely on), and `local_zone_name`, which now answers from the table
  and falls back to the old `tm_zone` / UTC / GMT logic only for a zone the
  table does not have (a POSIX `TZ` string, a zone added after generation).
  `local_offset_ms` is untouched: it was already Chromium's answer.
- Scope, as claimed: `Date.prototype.toString`'s parenthetical only.
  `BuiltinsIntl.cpp` (whose `timeZoneName` is another PR's file) was not
  opened.

## Verified

- `tests/suites/1377-date-tostring-prints-the-long-zone-name.cpp` — **212
  checks recorded from Chromium 158**: 210 parentheticals (seven zones ×
  fifteen years × January and July: UTC, Paris, New York, Kolkata,
  Casablanca, Lord Howe, Dublin) and two full `toString` lines (New York
  2026-07-15, Paris 1800-01-15 down to `GMT+0009`). **Red before the fix**
  — the old engine answered `LMT`, `PMT`, `WET`, `CET`/`CEST`,
  `EST`/`EDT`, `IST`, `+00`/`+01`, `+1030`/`+11`, `DMT` and the two full
  lines ended `(EDT)` and `(LMT)` — **green after**.
- The full name sweep re-run after the fix: **420 of 420** name values
  (14 zones × 30 instants) equal Chromium's, where the old engine differed
  on 13 of 42 swept lines.
- `make test` — **1203 suites, 0 failures**, cross-origin **114/114**;
  `python3 tools/ci/check_suites.py` — ok.
