# Phase 1607: relative units and calc() in the canvas font shorthand

## What was wrong

Phase 1484 landed the shared `font` accessor with a full shorthand
parse, but left a named slice unresolved: "Relative units beyond
em/rem/% (viewport units, `ch`/`ex`/`lh`) and `calc()` sizes still
parse differently from Chromium". Any shorthand using `vw`/`vh`/
`vmin`/`vmax` (or the `sv`/`lv`/`dv`/`vi`/`vb` variants), `ch`, `ex`,
`cap`, `ic`, `lh` or their root variants (`rch`, `rex`, `rcap`,
`ric`, `rlh`), or a `calc()`/`min()`/`max()`/`clamp()` size (or
weight, or oblique angle) was rejected whole and retained the
previous font. Two smaller divergences rode along: a fractional
weight such as `700.9` serialised as `bold` where Chromium reads
`700`, and an exact tie at the sixth significant digit (29.15625)
serialised `29.1562` where Chromium's dtoa prints `29.1563`.

## What changed

The shorthand parser now accepts every length unit Chromium takes
in a size, with the reference each resolves against:

- Viewport units (`vw`, `vh`, `vmin`, `vmax`, the `sv*`/`lv*`/`dv*`
  families, `vi`, `vb`) resolve against the canvas document's
  window — `vi`/`vb` follow the element's own writing mode.
  Detached HTML canvases resolve them too; offscreen they are 0.
- `ch` is the determinant font's `0` advance; `ic` is its font
  size; `lh` is its computed line-height. `ex` and `cap` are the
  `x`/`H` ink tops: for a connected normal-style font Chromium
  answers with hinted pixels, which Litebird approximates with the
  measured-ink bitmap `decoration_lines` already used for
  letter-spacing (exact at most sizes; ±1px at a few — see Still
  open); italic, detached, and unset/nonexistent determinant
  families answer with the raw outline ink, quantised to 1/64px,
  measured through a new `TrueTypeFont::glyph_ink_top`.
  Root variants take the root element's font the same way.
- `calc()`, `min()`, `max()` and `clamp()` sizes (and calc weights
  and oblique angles) evaluate with CSS Values typing: lengths,
  percentages and length-percentages stay apart until resolution;
  `+`/`-` need whitespace on both sides; `*` needs a number on one
  side, `/` a number on the right; division follows IEEE to
  infinity/NaN, which the size clamp saturates (NaN and negatives
  read 0px, infinity and overflow read 10000px); NaN poisons
  min/max/clamp to a NaN result; an infinite argument saturates
  inside min/max/clamp so `min(calc(1px * infinity), 5px)` is 5px;
  clamp is `max(MIN, min(VAL, MAX))`, MIN winning when MIN > MAX.
  A calc weight clamps to [1, 1000] (NaN reads 1); a calc oblique
  angle takes any value. `var()` and every other keyword inside a
  math function is rejected. The line-height after `/` accepts
  calc()s of number/length/percentage type at any sign, and bare
  lengths, and drops the value as before.

Detached HTML canvases keep Phase 1484's surrogate (default face
at 10px, raw ink) for the element units. The root-relative units
resolve against metrics captured once per document — the live
root as of the first connected font assignment, or a phantom 16px
default root if a detached resolution came first — frozen
thereafter, the way Chromium's cached root style behaves
(measured: a connected `1em` alone captures it too; a detached
`1rem` first locks the phantom for good; resizing the root after
capture does not move detached readings). The capture lives on
the document (`canvas_root_*` in `Document.hpp`); `set_font`
captures on connected assignment, `font_references` reads or
phantom-fills it. A shorthand whose family list is exactly the
generic `monospace` scales the surrogate and the bare
root-relative values by 13/16 — except `rem`, and except lengths
inside calc(), whose percentages compare against the unscaled
base and resolve unscaled unless the whole calc() result is still
a pure percentage, which scales (Phase 1484 measured the bare
split; the calc corners were measured here). Offscreen references
are fixed: em/rem/ic/ric 10px, ex/rex 5px, everything else 0.

Serialisation now keeps Chromium's quarter-floored weight for the
bold/normal decision (`700.24` reads back `bold`, `700.25` reads
`700`, `400.26` reads `400`; rendering still truncates to int),
and the size formatter pre-rounds half-up at six significant
digits so ties match Chromium's dtoa. References are still
resolved lazily by kind, and the environment (element and root
styles) is now computed once per assignment instead of once per
unit kind — no author code runs during a parse, so nothing can
move mid-assignment. Invalid values retain the previous font and
never throw, as before; `save`/`restore`, `reset`, resize, system
fonts and the renderer's own re-parse are unchanged.

## Verification

Main was `01bc640a90380d3a0ac97d8eb28a747b507a3418`. Save its
binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1607-both-contexts-font-relative-units.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1607.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **281 readings, 223 mended, 0
LOST and 0 wrong** — viewport units, determinant rules for
`ch`/`ex`/`cap`/`ic`/`lh` and the root variants (including
unset/nonexistent families), the detached surrogate and
lone-monospace bare-vs-calc split, the root-capture sequences
(phantom lock, live capture, frozen snapshot), the calc()
arithmetic/type/saturation tables, weight quantisation and
oblique/line-height calc()s, and the offscreen fixed-reference
matrix all match. A separate navigation page pins the
discarded-document behaviour: HTML contexts in a removed frame
read the default and ignore setters (relative units included),
while offscreen keeps applying them. The C++ suite covers the
connected determinant matrix, viewport ratios, the detached
surrogate and monospace split, both root-capture sequences, the
calc() valid/invalid tables with retained sentinels, weight
quantisation, and the offscreen matrix.

Predecessors in the same trial: Phases 1526, 1484, 1456, 1424,
1401, 1359 and 1345 and the older canvas pages are exact or
unchanged with 0 LOST, including the 368-reading Phase 1484 font
page; the 1019 metrics page's answers are identical to main (its
184 wrong readings against this Chromium are pre-existing on
main). The new relative-units pixel page is exact against
Chromium (0 browser differences; 13560 pixels changed vs main),
and the historic pixel pages are pixel-identical to main apart
from the pre-existing 1359/1345/1318 browser differences
(40/32/114 pixels, unchanged from main). The full test suite
passes: all 1392 suites, run as four sequential shard processes
(a single-process run in this sandbox flakes on worker-reply
waits far into the run; each such suite passes alone), plus the
114-check cross-origin suite. The 1607 suite also passes under
AddressSanitizer/UBSan — the sandbox cannot compile the whole
sanitizer test binary, so it was linked from the sanitizer
objects behind a one-suite harness with the same preamble.
After Phase 1607 a watch lot replayed main's history (#1621);
the delta was merged three-way (synthetic base = the trial
base's tree) and the checker, suite and docs checks re-passed
on the merged tree.

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1607.py --main MAIN_BINARY --candidate build/litebird`.
For 6000 cycles of an absolute-font measure interleaved with
three relative-unit assignments on a connected canvas, candidate
measured main median 0.085742667s, byte-identical main-copy
0.089415570s (+4.28%), candidate 4.051865837s (+4625.61%). Median
RSS was 40396 KiB for each; every checksum was 493362000.

The headline is dominated by work main did not do: it rejected
every relative unit at the size token without resolving any
style, while the candidate resolves the element and root styles
once per assignment — the same resolve main has paid for
`em`/`rem`/`%` assignments since Phase 1484 — plus the glyph
measures for `ch`/`ex`/`cap` on first use per face and size. A
plain absolute assignment still resolves nothing. The increase
buys Chromium's reference resolution; this is not a claim of
zero overhead.

## Still open

Measured residuals, none new in kind:

- Normal-style connected `ex`/`cap` are hinted pixels in Chromium
  and measured-ink bitmaps here: ±1px at some family/size pairs
  (serif at 10px and 40px, sans/mono cap at 20px, sans `ex` at
  33px), the same divergence `letter-spacing: 1ex` already had.
  Italic, detached and unset-family values use raw ink and match.
- A detached-subtree canvas read after a detached lock plus
  connected bare-root trials: Chromium answers the live root,
  Litebird the captured phantom (one reading in probing).
- Viewport units on a canvas in a never-loaded iframe document:
  Chromium answers 0, Litebird the frame size.
- Root-relative reads immediately after mutating the root style:
  Chromium answers from its cached root style until a fresh
  element's style is computed; Litebird resolves live. (The
  trial's root groups use a fresh canvas per group, the pattern
  that matches.)
- Detached root-relative units read while the document is still
  parsing resolve against the surrogate in Chromium; the pixel
  trial avoids them there.
- measureText at fractional sizes differs by ~0.03%: the stored
  serialised font is re-parsed at six significant digits for
  rendering (Phase 1484's design), where Chromium keeps the full
  float. Pre-existing.

The [task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
