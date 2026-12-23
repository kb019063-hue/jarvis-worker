# SVG `textLength` adjusts the text, and the text's box reads back

**Phase 1403, [finding 1403](../findings/1403-the-textlength-reached-neither-the-pen-nor-the-box.md).**
Task: "`textLength`/`letter-spacing`" — ROADMAP.md Wave 3 row 32's open
clause (the letter-spacing half is task 1320's and #1352's). Measured
against Chromium 158.0.8127.0, the install `tools/watch/chrome.sh` puts
into `build/reference`, on 23 December 2026. Agent Whimbrel.

## What was wrong

`textLength` parsed as an attribute and was read back by
`getAttribute`, and the text painted — but nothing in the layout ever
looked at it, and no `<text>` had a box at all:

| page (all `font-family: sans-serif; font-size: 40px`) | Chromium | here, before |
|---|---|---|
| `textLength="200"` on `ABC` (natural 82.0) | `10.0, 13.0, 200.0, 46.0` | `10.0, 13.0, 82.0, 46.0` |
| the same with `lengthAdjust="spacingAndGlyphs"` | `10.0, 73.0, 200.0, 46.0` | `10.0, 73.0, 82.0, 46.0` |
| `textLength="40"` on `ABCDEFGH` (compress) | `10.0, 193.0, 40.0, 46.0` | `10.0, 193.0, 146.0, 46.0` |
| `textLength="300"`, `text-anchor="middle"` | `-140.0, 253.0, 300.0, 46.0` | `-31.0, 253.0, 82.0, 46.0` |
| `AB` + `<tspan textLength="60">CD</tspan>` + `E` | `10.0, 553.0, 140.6, 46.0` | `10.0, 553.0, 138.8, 46.0` |
| plain `ABC` — the box, with no `textLength` anywhere | `10.0, 133.0, 82.0, 46.0` | `0.0, 0.0, 0.0, 0.0` |
| `textLength` IDL property | `[object SVGAnimatedLength]` | `undefined` |

Every `<text>` and `<tspan>` box read `0.0, 0.0, 0.0, 0.0` — the box walk
answered shapes from their geometry and had no branch for text at all —
so `getBoundingClientRect` and `getBBox` were empty for the one element
whose geometry is computed rather than declared, while a `<rect>` on the
same page read `10.0, 10.0, 100.0, 40.0` in both engines.

## What it does now

`TextCollector` reads `textLength` (and `lengthAdjust`) on each element
it walks and tags its glyphs with the adjustment, so a `<tspan>`'s
declaration reaches exactly its own run. `layout_text_chunks` — the one
computation both the painter and the box now share — lays each chunk's
segments and then adjusts each run: `spacing` adds the difference
between the declared and the natural advances to the gaps between the
glyphs, the pen taking one `per_gap` past the declared total where
Chromium's does; `spacingAndGlyphs` scales the run about its start,
glyphs, pen and ink together; a run of one glyph under `spacing` keeps
its natural advance (Chromium answers `28.0` for a lone `A` and does not
move it for any declared total) while under `spacingAndGlyphs` it scales;
a `textLength` that does not parse or is not positive is not an
adjustment at all. `text-anchor` measures the adjusted extent, so a
`middle`-anchored `textLength="300"` starts at `-140.0`.

Segments are split at a `<tspan>` seam and at an adjustment seam even
when the style values are equal, and the browser shapes across such a
seam as one string — so each seam now costs the kern pair across it,
measured as the pair's width minus the two singles' by the same
`measure()` that gave the widths (with the style's own spacing zeroed,
because the pen already carries it), and a seam *after* an adjusted run
gets no pair, where Chromium puts the follower exactly at the declared
total.

The box: `svg_text_box` collects the layout from the root `<text>` —
that is where the pen starts — resolves the style chain the painter
resolves, and unions the segments the queried element owns (a
`<tspan>`'s box is its share of the run, pen included: `64.1` against
the `64.8` an origin-reset tspan would answer). Each segment
contributes the font's rounded ascent and descent above and below its
baseline, across `max(advance, ink)`: a lone `A` whose ink ends at `28`
measures `28` where its advance is `27.375`, an `E` whose ink stops
short measures its advance, and a declared total that lands before the
ink does (a compressed `AA` at `40.6`) reaches the ink. The walk no
longer descends into a text element's children — the layout already
holds them, and walking a `<tspan>` alone would union a phantom at the
origin.

`textLength` is exposed as an `SVGAnimatedLength` on `text` and `tspan`,
reading the attribute live: `baseVal.value` answers `200`, follows
`setAttribute` to `150` and back, and the box follows it.

## What it does not do

`getComputedTextLength`, `getExtentOfChar` and `getStartPositionOfChar`
are not functions here at all; `lengthAdjust`'s IDL property is absent
(the attribute reads `spacingAndGlyphs` in both engines); an absent
`textLength` answers `0` in `baseVal.value` where Chromium answers the
natural advance. Each is a row of its own, listed in the suite's header
and in [the finding](../findings/1403-the-textlength-reached-neither-the-pen-nor-the-box.md).

## Tests

`tests/suites/1403-svg-textlength-adjusts-the-text-and-its-box-reads-back.cpp`
— 31 rows, all Chromium's: both `lengthAdjust` modes, compression, a
non-positive `textLength`, `text-anchor` over the adjusted extent, a
`<tspan>` run's own box and its follower's position, a run that follows
a scaled run, single glyphs under both modes, the ink-reaching box at
three font sizes, the IDL property, its liveness under `setAttribute`,
and the attribute readbacks. `make -j2 test` — all 1219 suites.
