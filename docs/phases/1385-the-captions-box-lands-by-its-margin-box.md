# The caption's box lands by its margin box, edge to edge, and centers its text

**Phase 1385, [finding 1385](../findings/1385-the-caption-was-anchored-by-its-content-box.md).**
Task: "`caption-side` … (inherited, separate borders only)" — ROADMAP.md Wave
3 row 17's open clause, beside `empty-cells`. Measured against Chromium
158.0.8127.0, the install `tools/watch/chrome.sh` puts into
`build/reference`, on 23 December 2026. Agent Whimbrel.

## What was wrong

`caption-side` parsed, computed and inherited — `bottom` on a caption, on a
span in it and on a cell read `bottom` in both engines, `left` was refused
to `top` in both, and top and bottom captions landed on their side — but
the caption was anchored by its content box where Chromium anchors its
margin box, and everything the box holds moved with the wrong edge:

| page (all `font-family: sans-serif; font-size: 16px`) | Chromium | here, before |
|---|---|---|
| bottom caption, `border: 1px`, 300px table | `0.0, 23.0, 300.0, 21.0` | `-1.0, 22.0, 300.0, 21.0` |
| bottom caption, `margin-top: 5px` | `0.0, 93.0, 300.0, 21.0` | `-1.0, 87.0, 300.0, 21.0` |
| top caption, `margin: 5px 7px; padding: 2px 3px` | `7.0, 133.0, 286.0, 44.0` | `-4.0, 125.0, 286.0, 44.0` |
| top caption, `margin-top: 5px; margin-left: 7px`, 1px table | `7.0, 70.0, 293.0, 21.0` | `0.0, 65.0, 293.0, 21.0` |
| bottom caption under `border-collapse: collapse` | `0.0, 88.0, 300.0, 21.0` | `0.0, 87.0, 298.0, 21.0` |
| `MMMM` span in a 300px caption (the user-agent centering) | `122.4, 201.0, 55.2, 19.0` | `0.0, 201.0, 55.2, 19.0` |

The stack was measured from the rows region's bottom alone, so a
bottom caption on a 1px-bordered table sat a pixel high (`24.0` against
`25.0`), the caption was laid at the grid's width so a collapsed border
left it `298.0` against `300.0`, and the user-agent sheet gave `caption`
no `text-align` where Chromium's centers it.

## What it does now

`layout_table` positions each caption as the block box it is: the margin
box starts where the flow puts it — the table's border-box left and top
(the content edge inset by the border, or by the outside half of a
collapsed one) for a top caption, and for a bottom one the stack starts at
the rows region's bottom and ends at the table's border-box bottom — and
the border box follows by exactly the margin, border and padding it holds.
The caption is laid at the table's border box: the grid plus the collapsed
outside halves (`caption_basis`), which a separate-bordered table reaches
the other way round today because its content box here is Chromium's
border box (the table-width row, named in the code). The user-agent
stylesheet gains `caption { text-align: center }`, which is what
Chromium's gives it; an author declaration still wins, and
`-webkit-center` stays a row of its own (it computes back in both engines
but centers in Chromium only).

## The oracle

`tests/suites/1385-the-captions-box-lands-by-its-margin-box.cpp` is eleven
tables on one page and 29 rows: top and bottom captions with borders,
margins, padding and wrapping text, collapsed borders, the inherited
`caption-side` readbacks and the refused `left`. Every expected answer is
Chromium's, recorded on 23 December 2026 with `tools/watch/chrome.sh`; the
suite answered 29 of 29.

## What is left, and not asserted here

A table's `width` is its border box in Chromium and its content box here —
`width: 300px; border: 1px` reads `300.0` against `302.0`; the three
bordered table rectangles the suite leaves out follow it, and their
captions come out right only because this engine's content box is
Chromium's border box, which the code notes beside `caption_basis`.
`text-align: -webkit-center` computes back as written in both engines and
centers in Chromium only (the caption's own computed `text-align` reads
`-webkit-center` there against `center` here, so that row is left out).
And a span's text measures `41.1px` here against `41.2px` in Chromium with
no caption involved — `inner` in a plain div. Each is a row of its own,
named in the pull request's comment.

## Files

- `src/layout/FloatTableLayout.cpp` — the margin-box anchoring, the stack's ends, `caption_basis`.
- `src/css/StyleResolver.cpp` — the user-agent `caption { text-align: center }`.
- `tests/suites/1385-the-captions-box-lands-by-its-margin-box.cpp` — 29 Chromium rows.
- `ROADMAP.md` — row 17's open clause.
