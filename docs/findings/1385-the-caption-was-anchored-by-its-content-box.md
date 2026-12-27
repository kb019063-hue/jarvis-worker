# Finding 1385 — the caption was anchored by its content box

**Status: fixed** for the row's question: a caption under `caption-side`
lands by its margin box where the flow puts it — the table's border-box
left and top, the stack ending at the table's border-box bottom — its
border box follows by the margin, border and padding it holds, it is laid
at the table's border box (the grid plus the collapsed outside halves),
and the user-agent sheet centers its text as Chromium's does. What is left
is what the phase found and did not do: a table's `width` is its border
box in Chromium and its content box here (`width: 300px; border: 1px`
reads `300.0` against `302.0`, and the bordered tables' captions follow
it through the compensation named beside `caption_basis`),
`text-align: -webkit-center` computes back in both engines but centers in
Chromium only (`MMMM` in a 300px caption reads `122.4` against `0.0` under
an author declaration, and the caption's computed `text-align` reads
`-webkit-center` there against `center` here), and a span's text measures
`41.1px` against Chromium's `41.2px` with no caption involved (`inner` in
a plain div) — each a row of its own.

**Severity:** on the phase's page (`font-family: sans-serif; font-size:
16px`, an 800px body), a bottom caption with `border: 1px` under a 300px
table read `-1.0, 22.0` against Chromium's `0.0, 23.0`; with
`margin-top: 5px` it read `-1.0, 87.0` against `0.0, 93.0`; a top caption
with `margin: 5px 7px; padding: 2px 3px` read `-4.0, 125.0` against
`7.0, 133.0` — off by exactly margin + border + padding — and on a
1px-bordered table with `margin-top: 5px; margin-left: 7px` it read
`0.0, 65.0` against `7.0, 70.0`. Under `border-collapse: collapse` the
caption was `298.0` wide against `300.0` and a pixel high (`87.0`
against `88.0`); a bottom caption on a 1px-bordered table sat at `24.0`
against `25.0`. The text was not centered: a 55.2px `MMMM` span in a
300px caption read `x 0.0` against Chromium's `122.4`.

## How it was found

Selection for ROADMAP.md Wave 3 row 17: the open clause names
`caption-side` beside `empty-cells`, and a first probe from Phase 1351's
comments had already shown the caption one pixel high. The wider probe
(separate and collapsed borders, margins, padding, wrapping text,
inheritance, the refused `left`) measured every box against Chromium 158
through `tools/watch/chrome.sh`; the property's computed and inherited
readbacks matched everywhere, so the whole defect was the caption's box —
anchored by its content box where Chromium anchors its margin box — and
the user-agent sheet's missing centering.

## Described in

[Phase 1385](../phases/1385-the-captions-box-lands-by-its-margin-box.md),
`tests/suites/1385-the-captions-box-lands-by-its-margin-box.cpp` (29 rows,
Chromium-recorded, 29 of 29 answered).
