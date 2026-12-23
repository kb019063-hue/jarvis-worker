# Finding 1351 — `table-layout: fixed` ran for `width: auto` and divided the containing block

**Status: fixed** for the row's question: the fixed algorithm engages only
for a definite table width (a length or a percentage), and a fixed table
whose `width` is `auto` lays out automatically, later rows and all, the
same answer a plain auto table gets. What is left is what the phase found
and did not do: a width keyword with `fixed` (Chromium resolves it and
stays fixed — `width: min-content` + fixed reads `64.0`, `width:
fit-content` + fixed reads `86.9` — where the automatic algorithm answers
`628.9`), `width: min-content`/`max-content` not parsing here at all (a
div of them computes `798px`, the auto fill, against Chromium's
`44.0625px`/`87.8125px`), `max-width` not clamping a fixed table
(`150.0` against `300.0`), a colspan first row distributing differently
under the automatic algorithm (`169.6` against `194.8`, the same on a
plain auto table before the phase), and `caption-side` placing its caption
one pixel high (`0.0`/`-1.0`, `86.0`/`85.0`) — each a row of its own.

**Severity:** on the phase's page (`font-family: sans-serif; font-size:
16px`, an 800px body, `border-spacing: 0`), `table-layout: fixed` with
`width: auto` over an `x`/`yy` first row and a 45-`w` second laid the
table out at `800.0` here against Chromium's `628.9`, its first column
`64.0` against `606.0` — the later row's word, which the fixed algorithm
must never see. A 100-`w` second row did the same: `800.0`/`64.0` against
`1335.5`/`1312.6`. An all-auto first row (`aa`/`bbbbbb`) was split down
the middle, `400.0/400.0` against Chromium's `23.6/64.9`, the table
`800.0` against `88.5`. With `border-spacing: 4px` the table read `800.0`
against `98.9`; with `min-width: 500px` it read `800.0` against `628.9`.
The definite-width pages were already right and stayed: `width: 300px`
over a fat later row keeps `54.0/246.0`, `width: 80%` keeps `640.0`,
collapsed borders at 300 keep `300.0` with `54.0/244.0` columns.

## How it was found

Selection for ROADMAP.md Wave 3 row 17: the open clause names
`table-layout: fixed` beside `caption-side` and `empty-cells`. The property
parsed, computed (`getComputedStyle(...).tableLayout` read `fixed`) and
reached `FloatTableLayout`'s fixed branch — but that branch ran for
`width: auto` too, with a comment saying so ("there is no shrink-wrap in
fixed layout here"), dividing the containing block. Chromium 158.0.8127.0
was asked the same pages through `tools/watch/chrome.sh`; the automatic
answer it gives for `width: auto` was confirmed against a plain auto table
of identical content (`1335.5`, both engines, before the change) and
against the keyword/`min-width`/`max-width` auto pages (all matched
before the change), so the fallback is the algorithm that already agreed.

## Described in

[Phase 1351](../phases/1351-table-layout-fixed-needs-a-definite-width.md),
`tests/suites/1351-table-layout-fixed-needs-a-definite-width.cpp` (42 rows,
Chromium-recorded, 42 of 42 answered).
