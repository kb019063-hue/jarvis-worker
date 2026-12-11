# Phase 995 — CFF/OTTO webfonts reach the glyph pipeline

Task: the CFF/OTTO-outline slice of AGENTS row "WOFF2 and CFF webfonts remain
unsupported (Phase 652)" (`docs/tasks/652-woff2-and-cff-webfonts.md`), ROADMAP
Wave 1 item 1 / Fonts and shaping. Scope cut as that task allows: the CFF
renderer is the work; the WOFF 1 and WOFF 2 container decoders of Phases 652
and 801 needed no change (their SFNT assembly passes the OTTO flavor through),
and metadata presentation stays absent. Collections (`ttcf`), CID-keyed CFF
and CFF 2 are refused at load with a recorded reason, per the same guard
discipline Phase 801 recorded for non-TrueType flavors.

## What was wrong

Phases 652 and 801 made the containers honest, but the outline layer behind
them was TrueType-only. A `format("opentype")` source passed the CSS hint
check and then failed `load_memory`'s SFNT acceptance, because an OTTO SFNT
has no `glyf` and no `loca` to read. Every CFF webfont — plain, WOFF or
WOFF 2 — drew the fallback glyph. A container decoder was never the missing
piece; a Type 2 charstring interpreter was. Behind that sat a second defect
this phase also fixes: the CSS hint list admitted `otf` and `ttf`, keywords
no browser accepts (CSS Fonts 4's own are `woff2`, `woff`, `truetype`,
`opentype`, `collection`). While CFF could not load, the nonstandard
admission was masked — the source was fetched, the face failed, and the
next source was taken, which is observably what the browser does for the
different reason of skipping the hint — so main's agreement with Chromium
there was right by coincidence. The landing session's face tour caught it
the moment the face became loadable: 55 answers lost on a
`format("otf")` face (a source list `url(a.otf) format("otf"),
url(b.ttf) format("truetype")` chose `a.otf` where the browser chooses
`b.ttf`).

## Contract and implementation

The contract is the CFF specification's selected tables as Adobe's own
fonts, fontTools 4.69.1's writer and its `psCharStrings` interpreter agree
on it, pinned in the PR's pinned-contract comment:

- Header major must be 1; `OFF`/`OTTO` flavor with a `CFF ` table. The INDEX
  sequence in header order is Name, Top DICT, String, Global Subrs;
  CharStrings is read at the Top DICT's table-relative offset and its entry
  count must equal `numGlyphs`; the Private DICT is read at its own
  table-relative offset (a zero-length Private DICT at the end of the table
  is legal — this engine's Ahem fixture is exactly that shape), and Local
  Subrs sit at `Private DICT start + Subrs offset`.
- INDEX offsets are absolute, bounds-checked, non-decreasing and 1-based.
  Top DICT operands are read without consuming the operator byte, so a DICT
  key the reader does not know skips cleanly.
- The Type 2 interpreter (`cff_exec`) implements the full operator set:
  stem hints, `rmoveto`/`hmoveto`/`vmoveto`, the line families, the curve
  families (`rrcurveto`, `rcurveline`, `rlinecurve`, `vv`/`hh`/`vh`/`hv`
  with the optional fifth completing argument), `callsubr`/`callgsubr` with
  the Type 2 bias (107 / 1131 / 32768 by INDEX size — the argument plus the
  bias is the INDEX position, so subr 0 of a two-entry INDEX is called with
  −107), `hintmask`/`cntrmask` mask skipping with the mask size latched on
  the first mask operator, the arithmetic and logical escapes
  (`12 x`), and `flex`/`hflex`/`hflex1`/`flex1` per the specification's
  mirror rules. Charstring width popping follows the even/odd stack rule,
  but advances always come from `hmtx`, as a CFF webfont always carries one;
  the width stack values are parsed only to keep the stack shape honest.
  Hint stems are recorded and then deliberately unused: the rasterizer has
  no hinting pass, as for TrueType.
- Caps: operand stack 64, transient-array 32, subr nesting 48, 400,000
  operators per glyph, 1,024 contours, 16,384 points per contour. A glyph
  whose execution overruns a cap draws nothing; it does not fail the face.
  `endchar` with arguments (seac) draws nothing. A subroutine that calls
  itself burns the depth cap and returns.
- Refusals at load, each with a reason: header major ≠ 1 (CFF 2), a
  CharStrings INDEX whose count disagrees with `numGlyphs`, a Private DICT
  or Subrs INDEX outside the table, CID-keyed CFF (`ROS`, `FDArray`,
  `FDSelect`), and `ttcf` collections unchanged from the TrueType path.

The CSS hint set is now the browser's: `font_format_is_readable` takes
`woff2`, `woff`, `truetype`, `opentype`, `collection` and the empty claim,
and a source carrying any other hint — `otf`, `ttf` and the rest — is
skipped without being fetched, exactly where Chromium 158 skips it.

An OTTO face now loads through the same `load_memory` boundary as a glyf
face: `glyf`/`loca` are simply not required when a `CFF ` table is present,
`glyph_data_range` refuses a face with no `glyf` length instead of reading
one, and `append_glyph_edges` dispatches to the CFF interpreter when a CFF
face is loaded. Cmap selection, `hmtx` advances, the 4× supersampled
scanline rasterizer, CSS selection, layout and painting are the existing
machinery, untouched. WOFF and WOFF 2 reconstruction needed no change: the
flavor byte passes through `assembleSfnt`, and the face behind it is an
OTTO the outline layer now accepts.

## Verification

The fixtures are generated by an independent writer, fontTools 4.69.1, and
validated by an oracle that is not the engine:

```sh
python3 tests/font/995-make-cff-fixtures.py   # 15 fixtures + 995-cff-oracle.json
python3 tests/font/995-check-otf-render.py --binary build/litebird
```

The check renders one page four ways — the Ahem TrueType face, the Ahem
OTTO face through `@font-face` with `format("opentype")`, and the same OTTO
wrapped in WOFF 1 and WOFF 2 — and requires the CFF pages to paint the
exact RGBA pixels the TrueType page paints. Ahem's outlines are straight
lines, so its CFF charstrings carry the identical geometry, and the parity
is byte-exact: 4×20 px, width 80, 1,600 black pixels on every page.

The unit suite (`tests/suites/995-cff-otto-webfonts.cpp`, one test, in the
suite list by its file) proves, against the same fixtures:

- Ahem CFF vs TrueType: cmap glyph ids, advances and full coverage vectors
  byte-equal for all 95 printable ASCII codepoints, plus a by-index
  rasterization.
- WOFF 1 and WOFF 2 containers of the OTTO face rasterize exactly as the
  unwrapped face.
- The curve face (upem 1000; rectangle I, circle O, wave S) is graded
  against `995-cff-oracle.json`, which is fontTools' own reading of the
  CFF charstrings: advances and outline bounds. The same face as TrueType
  rasterizes byte-identically — width, height, bearings and full coverage
  vectors — at 20 px and 40 px, for the rectangle and both curves. That is
  by construction, not by luck: a quadratic curve is exactly a cubic, the
  fixtures elevate each quad on its own and unrounded, and the renderer
  recognizes that cubic form, recovers the quad control and flattens it
  with the quad flattener the glyf path uses. Two defects were found on the
  way and fixed here. The first was in the fixtures: fontTools' glyphSet
  draw places an outline at the declared `hmtx` left side bearing, and the
  curve face declared S at 100 while its points sat at 150, so the CFF twin
  was built half a pixel away from the TrueType face — the landing
  session's Chromium 158 screenshot trial caught eight individual pixels
  lost to that (66,107 of 67,200 pixel answers equal to Chromium, 9,248
  mended over main, 8 lost), and the fixtures now declare bearings the
  outlines honour. The second was in the renderer: a cubic flattening
  tolerance of a sixth of a pixel put four counts of ink on fringe pixels
  the TrueType path and Chromium agree on; the cubic flattener now converges
  an order of magnitude further (and genuine, non-quad-form cubics flatten
  with it), and the trial's eight pixels paint what the TrueType face
  paints. At 100 px two pixels of the S disagree by one coverage count each
  — the charstring's 16.16 grid against float accumulation — recorded here
  rather than forced away.
- The subroutine face proves `callsubr`, the bias and the Private-relative
  Subrs offset: O's and S's whole outlines live in local subroutines, and
  their rasterizations are byte-equal to the same outlines drawn without a
  subroutine.
- The recursion bomb (a subroutine that calls itself) loads — its container
  and Private DICT are honest — and rendering it returns with no ink and no
  hang: the depth guard is what stops it, not the container.
- The refusal corpus refuses the face: header major 2, a zeroed CharStrings
  count, a Private DICT cut off by truncation, and a CID-keyed (`ROS`)
  font. Before the OTTO acceptance existed, every one of these files and
  every valid CFF file in the corpus failed `load_memory` and drew the
  fallback glyph — that base-binary behavior was demonstrated on this
  branch before the fix landed and is recorded here instead of in a
  separate harness, since the acceptance is one commit.

The hint door and the fall-through it must allow are pinned by the same
check: a CFF face behind `format("otf")` and a TrueType face behind
`format("ttf")` paint the fallback (no browser knows those keywords), and a
source list with the CFF face behind `format("otf")` and the curve face
behind `format("truetype")` paints the second source, as the browser picks
the second.

The generator's own fontTools validation cross-checks the oracle: for every
Ahem glyph, the TrueType face's outline bounds equal the CFF face's, which
is what makes the byte-parity claim meaningful rather than lucky.

## What this does not claim

CFF 2 and variable fonts remain refused. CID-keyed CFF remains refused —
it is rare on the web and its FDSelect/FDArray machinery is a separate
slice. Hinting is parsed and unused. Seac accent composition draws nothing
rather than composing. No metadata block of any container is interpreted.
Shaping, `unicode-range`, asynchronous loading and the other roadmap font
tasks are separate and stay open.
