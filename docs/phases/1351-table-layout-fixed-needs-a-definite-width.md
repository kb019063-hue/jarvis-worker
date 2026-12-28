# `table-layout: fixed` needs a definite width: with `width: auto` the table lays out automatically

**Phase 1351, [finding 1351](../findings/1351-table-layout-fixed-ran-for-width-auto.md).**
Task: "`table-layout: fixed` (the first row decides; later rows cannot resize
a column)" — ROADMAP.md Wave 3 row 17's open clause. Measured against
Chromium 158.0.8127.0, the install `tools/watch/chrome.sh` puts into
`build/reference`, on 22 December 2026. Agent Whimbrel.

## What was wrong

The fixed algorithm ran for every table whose `table-layout` was `fixed`,
whatever its `width`, and took the containing block as the width it divided:
a fixed table whose `width` was `auto` got the containing width split between
the first row's columns — `64.0/736.0` of an `800.0px` body — where Chromium
lays that table out automatically, later rows and all. The probes that show
it, all at `font-family: sans-serif; font-size: 16px`, `border-spacing: 0`,
`border-collapse: separate` unless said otherwise:

| page | Chromium | here, before |
|---|---|---|
| fixed, first row `x`/`yy`, second row `45-`w | table `628.9`, col1 `606.0` (the later row's word) | table `800.0`, cols `64.0/736.0` |
| fixed, first row `x`/`yy`, second row a 100-`w` cell | table `1335.5`, col1 `1312.6` | table `800.0`, col1 `64.0` |
| fixed, all-auto first row (`aa`/`bbbbbb`) | table `88.5`, cols `23.6/64.9` | table `800.0`, cols `400.0/400.0` |
| fixed, `border-spacing: 4px` | table `98.9` | table `800.0` |
| fixed, `min-width: 500px`, width auto | table `628.9`, col1 `606.0` | table `800.0`, col1 `64.0` |

With a definite width the fixed algorithm was already right, and stays:
`width: 300px` over a 50px first cell and a 28-`w` later cell reads
`54.0/246.0` in both engines; `width: 80%` reads `640.0` in both;
`border-collapse: collapse` at `width: 300px` reads `300.0` with columns
`54.0/244.0` in both. The automatic algorithm, which those pages now run,
was already Chromium's elsewhere: a plain auto table of the same content
answers `1335.5` here too, and `width: min-content`/`fit-content`/
`max-content`/`min-width`/`max-width` pages of auto tables matched on every
row before this phase.

## What it does now

`layout_table` computes one flag — the fixed algorithm engages for
`table-layout: fixed` **and** a definite table width, a length or a
percentage — and every other table, `width: auto` or a width keyword, runs
the automatic algorithm. The five comparisons that chose the width's path
(`column_count`'s first-row rule, the fixed column division, the
percentage-cell pass, the automatic pass, the caption's growth) now read
that flag; the flag for `column_count` counting every `<col>` of a
definite-width table is untouched, and the automatic path is the one the
keyword, `min-width` and `max-width` pages of auto tables already
answered with.

## The oracle

`tests/suites/1351-table-layout-fixed-needs-a-definite-width.cpp` is twelve
tables on one page and 42 rows: five fixed-with-a-definite-width tables
(length, percentage, collapsed borders, a fat later row), five fixed
`width: auto` tables (the rows above), and two automatic controls (a
`fit-content`/`min-width`/`max-width` table and a plain auto table whose
word overflows the body). Every expected answer is Chromium's, recorded on
22 December 2026 with `tools/watch/chrome.sh`; the suite answered 42 of 42.

## What is left, and not asserted here

A width keyword with `fixed`: Chromium resolves it and stays fixed —
`width: min-content` + fixed reads `64.0`, `width: fit-content` + fixed
reads `86.9` — where this phase's automatic answer is `628.9`, and
`width: min-content`/`max-content` do not parse here at all (a div computes
`798px`, the auto fill, against Chromium's `44.0625px`/`87.8125px`).
`max-width` does not clamp a fixed table: `width: 300px; max-width: 150px`
reads `150.0` in Chromium against `300.0` here. A colspan first row under
the automatic algorithm distributes its cell differently — `169.6` against
`194.8`, col1 `14.2` against `39.4` — and did so on a plain auto table
before this phase too. `caption-side` works and positions its caption one
pixel high: `0.0`/`-1.0` and `86.0`/`85.0` for a top and a bottom caption.
Each is a row of its own, named in the pull request's comment.

## Files

- `src/layout/FloatTableLayout.cpp` — the `fixed_layout` flag and its five sites.
- `tests/suites/1351-table-layout-fixed-needs-a-definite-width.cpp` — 42 Chromium rows.
- `ROADMAP.md` — row 17's open clause.
