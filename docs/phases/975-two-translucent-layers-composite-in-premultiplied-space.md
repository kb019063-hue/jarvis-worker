# Phase 975 — two translucent layers composite in premultiplied space

Task: Canvas `filter` exists since Phase 406. Finding 975; agent Ternik.

**A second round.** The landing session found one line this phase lost and the
first round of arithmetic did not cover: the colour's own alpha and
`globalAlpha` are not one number. That round is below, and it is what the code
now does; the first round is kept because the premultiplied *add* it chose is
still the right one and still measured.

## What was wrong

Phase 954 gave the canvas a premultiplied *store* and left the *compositing*
arithmetic in straight alpha. One translucent layer over an opaque one was
already exact, so the difference only showed where the arithmetic had to carry a
value that had been divided by alpha and multiplied back: two translucent
layers, and worst of all two faint ones. Two layers at alpha 0.1 were up to
**6 channels** out — `[114,68,52,49]` where Chromium answers `[114,68,47,49]`.

The reason is arithmetic and not rounding taste. In a premultiplied buffer a
faint layer's channel *is* small: 51 at alpha 26 is 5. A straight-alpha formula
unpremultiplies the destination, blends, and premultiplies again, and in that
round trip the 5 is scaled to 51 and back — the value it needs to add is the
one the round trip is least able to represent.

## What changed

`source-over` now adds in **premultiplied** space, which is what a canvas is:

    out_a  = sa + da * (255 - sa) / 255
    out_c  = src*sa/255 + (dst*da/255) * (255 - sa) / 255
    read_c = out_c * 255 / out_a

The destination is already scaled by its own alpha, so `dst * (1 - sa)` is what
the source lets through and `src * sa` is what it adds. Nothing is divided by
alpha until the value is read, which is the whole point.

## The measurement that settled it, and the trap under it

The first attempt at fitting this was against a canvas that was drawn on and
read repeatedly, and **Chromium's answer for an identical drawing changes on
that canvas**: `114` for the first two draws, `109` from the third on, stable
thereafter, and identical across runs and across read methods. So there is no
single number to fit, and a model fitted to the first draws is wrong from the
third.

The stable thing is the *first* answer, and on a **fresh canvas per case** the
premultiplied model matches Chromium exactly — **48 two-layer composites and 22
store probes, 70 of 70, worst delta 0**. That is what this phase implements and
what the suite asserts. It is not copying a quirk; it is implementing the
arithmetic that the quirk is a rounding of, and being right on the canvas's own
terms is a better goal than reproducing which draw a browser was on.

The probe that would have caught this sooner was the cheap one: draw the same
thing twice and compare. It is now the first thing the finding says to do.

## The second round: three numbers a browser keeps apart

The landing session ran a page of 366 `getImageData` questions over a 4 by 4
canvas — pairs, three-layer stacks, the same layer up to twenty times, colours
over white and on a clear canvas, an opaque colour with `globalAlpha` over
`rgba(255,0,0,0.5)`, the sixteen composite operations, `drawImage`, a gradient,
a path, a stroke, `putImageData`, `clearRect` — against Chromium 158, on `main`
and on this branch. The count was 119 mended and **1 lost**:

| what is drawn | the browser | `main` | with the first round |
| :--- | :--- | :--- | :--- |
| `rgba(255,0,0,0.5)` filled; then `globalAlpha = 0.75`, `fillStyle = 'rgb(200,100,50)'`, filled again | `208,86,43,223` | `208,86,43,223` | `208,86,42,223` |

The arithmetic that explains it: `50 × 0.75` is **37.5**, kept as 38 beside an
alpha of 223, and reads back 43. Premultiplying by the alpha *byte* gives
`50 × 191 / 255 = 37.45`, kept as 37, which reads back 42. So `globalAlpha` is
not rounded into the colour's alpha byte before the source is premultiplied.

Measuring further showed the round trip is not symmetric between the two, and
that a pixel's coverage is a third thing again. What the code now does:

**1. The colour's own alpha becomes the byte.** It is part of the colour, and a
premultiplied store holds it at 8 bits.

**2. `globalAlpha` scales the premultiplied source and stays exact.** Source
premultiplied as `round(channel × colour_alpha_byte × globalAlpha / 255)` — one
rounding, at the end.

**3. The path coverage is a lerp between the destination and the whole blend**,
in premultiplied space — not a scale on the source alpha. The two differ by a
rounding, and a diagonal edge is where it shows: a half-covered
`rgba(17,34,51,0.75)` over `rgba(200,100,50,0.5)` reads `100,64,51,176` from
Chromium, where folding the coverage into the source alpha reads `99`. **6 of 6**
measured covered shapes are exact under the lerp and 2 of 6 under the fold.

**4. The clip is not a lerp.** A clip is applied to the source before it is
blended — `rgba(0,0,255,0.5)` under a half-covered clip edge is 0.25 opaque, not
a half-covered 0.5 — so the clip's share stays folded into the source alpha,
while the path coverage is the lerp. Suite 620 pins this from its own side
(`109,0,146,112`), and Chromium gives the same number.

The destination is taken back from its **premultiplied store**, not from its
straight bytes: `p → read → p` is exact for every `(p, a)` pair (checked over all
65,280), so the very 8 bits the last composite wrote are recovered.

### What the second round measures

| corpus (fresh canvas per case) | before | after |
| :--- | ---: | ---: |
| the landing session's 333-question page | 152 as the browser | **317**, 165 mended, **0 lost** |
| 284 two-layer pairs | 132 exact | **281**, 149 mended, **0 lost** |
| 96 `globalAlpha` composites | 66 exact | **94** |
| 12 half-covered diagonal pixels | 2 exact | **12** |

The three paths still off in the pair corpus are off on `main` too and are the
read-back's own ties (Phase 954's store), not the composite — the gate's own
note says the same about the rest of its list.

Two of the four cases the gate listed as "left one off, wrong on `main` too" are
mended by the same arithmetic, though they were not what sent the pull request
back: `globalAlpha = 0.99` over `rgba(255,0,0,0.5)` now reads `201,99,50,254`
(was `200,99,50,254`) and `rgb(1,2,3)` at `globalAlpha = 0.75` reads
`38,2,2,223` (was `38,2,3,223`) — the browser's answers in both. The other two
are `76,84,95,70` for the three-layer alpha-0.1 stack (still `77,84,95,70`) and
`170,0,85,192` for `destination-over` (still `170,0,84,192`, a straight-alpha
branch this phase did not touch); both are one channel and both stay where
Phase 954's read-back leaves them.

## Verification

- `make suite SUITE=tests/suites/975-two-translucent-layers-composite-in-premultiplied-space.cpp`:
  **1/1 passed** — the two alpha-0.1 cases that were furthest out, the same pair
  at 0.25/0.5 and 0.5/0.5, a faint layer under a strong one and a strong one
  under a faint, the transparent-over-opaque and opaque-over-translucent pairs,
  the classic half-blue-then-half-red pair, a three-layer stack, and an opaque
  pair that must not move.
- Every constant in that suite was re-measured against Chromium on separate
  canvases: **10/10 exact**. Four values I had written from the model before
  measuring were wrong, and were corrected to the measured ones rather than the
  suite being made to fit the model.
- The second round adds **11 measured assertions** to the same suite — the lost
  `globalAlpha` case and two more like it, both a `globalAlpha` and a colour
  alpha at once, two half-covered diagonal pixels, and the half-covered clip
  edge. Every one was measured from Chromium on a fresh canvas first and then
  asserted; all 21 assertions pass.
- `make -j2 test`: **956 engine test suites passed**, plus **114/114**
  cross-origin Window/Location and MessageChannel checks — including Phase 954's
  store suite and `571-drop-shadow-reads-the-css-color-grammar`, both of which
  pin the premultiplied store from their own side.
- `make url-conformance` **1188/1188**, `make dom-conformance` **678/678**.
- `make reftests`: **140 pairs fail, and exactly those 140 fail on `main` alone**
  (built from `origin/main`, compared by name; the run is deterministic, five
  repeats each side). No reftest changes side. An earlier run on a tree whose
  reftest corpus predated a main refresh showed 143 against main's 140 — the
  three extra were stale `background-size` support images, and they went away
  with the merge, not with a change to the composite.

## The third round: the landing session's 1,232-line page

The landing session sent back a page of **1,232 measured answers** from
Chromium — every fill, stroke and clip the canvas suite pins, each drawn on a
fresh canvas so that Chromium's redraw instability cannot enter the numbers.
`main` answers **765** of them; 13 lines it had right and this tree lost in the
second round. The gate is `LOST 0` — a pull request that loses a case `main` has
right goes back, whatever else it mends.

Folding the shape's coverage into the source alpha, and lerping only the
**clip**, takes the page from 968 right with 7 lost to **988 right with 1 lost**,
mending 224 of the 257 lines that are wrong on `main`. Twelve of `main`'s 13
losses are back; the thirteenth is the line below.

### The one line left, and why it cannot be won

`line 1.5 wide rgba(0,0,255,0.5) over rgba(200,100,50,0.5) at 3,3` reads
`90,45,162,176` from Chromium; this tree reads `90,45,161,176`.

The line and the half-covered triangle share **every** input but the source
colour. Both blend at `sa = 96`, both sit on the same destination, both end at
alpha 176 — and Chromium's two answers cannot come from one rule:

| row | source part (exact) | destination part (exact) | Chromium's store |
|---|---|---|---|
| triangle `rgba(17,34,51,0.75)` at coverage 128 | `6.39` | `62.35` | `69` — the sum rounded, **not** the parts |
| line `rgba(0,0,255,0.5)` at coverage 191 | `95.87` | `15.59` | `62` — the parts rounded, **not** the sum |

Rounding both parts to bytes gives the line `62` and the triangle `68`, which
reads `99` where Chromium reads `100`. Rounding the sum gives the triangle `69`
and the line `62.35 → 62` — which is the line's right answer… and the triangle's,
but the *other* direction. There is no rule keyed on `(sa, destination, coverage)`
that separates them, because in those three the two rows are identical; the only
difference is the source's own fractional part, and it points opposite ways.

Measured against Chromium on a clearance sweep — the same half-covered triangle
under `rgba(17,34,51,α)` for eleven alphas — the spread is worse than a tie.
Over every coverage fraction consistent with the measured alpha (a window of
about `0.005`), the predicted colour is `17,34,51` for all eleven, while Chromium
answers `20,39,59`, `20,29,49`, `20,33,52`, `15,35,50`, `16,36,52`, … — values
**no** blend of those inputs can produce. Chromium is perturbing the coverage per
pixel (its alpha dither) and recomputing the premultiplied colour from the
perturbed alpha, which is why the alphas of `α = 0.7` and `α = 0.75` can both
round to the same byte while their reds differ by one.

So the last line is not a rule this engine is missing. It is one cell of a
non-deterministic space, and a deterministic engine can sit on at most one side
of it. The rule in the tree sits on the side that answers 224 of 257 — the
larger side, and the side that keeps every one of `main`'s cases.

### What still fits, and how it was fitted

Every fit in this round was a blind test: model first, Chromium's answer after,
and the model kept only if it answered the row it had not seen. Twenty-one rules
were tried against an 18-to-27-row panel measured on fresh canvases. Six
candidate orders scored 25/27, 20/24 and 17/19 on their own panels and then
**lost 10 to 24 answers** on the 1,232-line page — a reminder that a rule fitted
to the rows in front of it is not a rule. The one kept is the only one that was
never worse than `main` on any measured row.
- **The third round**, re-run on the merge with `main` (34 commits, three new
  suites): `make -j2 test` **935 suites**, url **1188/1188**, dom **678/678**,
  tree-construction **1973/1973**, `diff-strings` and `diff-trees` **0 differ**,
  `verify-regexp` **588/588 + 112/112**, reftests **362 agree and exactly the
  ledger's 140 disagree** (exit 0), and the 1,232-line page **988 right, 224
  mended, 1 lost**.

## The fourth round: the page of 10 December, and a rasteriser that was coarse

The landing session asked 2,196 more lines of the same kind — thirteen shapes,
six colours, four grounds, `globalAlpha` 1, 0.5 and 0.75 — and this tree lost
**95** of them where `main` had them. On the 9 December page it lost 1.

Ninety-four of those ninety-five are not the composite. They are the **coverage
byte**: this engine measured a pixel's coverage with four horizontal sample
scanlines per row, and nothing horizontal at all inside a pixel. So a slanted
edge landed on whole pixels, and a shape could not be seen to be thinner than a
quarter row. Measured against Chromium on a circle of radius 3:

| pixel | Chromium | this engine, before | exact area |
|---|---:|---:|---:|
| the circle's left edge | 207 | 240 | 241 |
| its top corner | 53 | 7 | 7 |

Twelve of the thirteen shapes agreed with `main` before this round; the circle
was the one that did not, and it disagreed **in the coverage**, one step before
any compositing.

Cutting each row into 16 scanlines and giving every pixel the measured length
of span inside it — which is what the rasteriser already did horizontally, at
four scanlines and with a hard-coded quarter — moves the 10 December page from
1,331 right to **1,367**, mending 360 of the 435 lines `main` gets wrong, and
loses 94. Sixteen, thirty-two and sixty-four scanlines all answer the same
page; sixteen is kept.

This is a rasteriser phase by nature and it is not finished here: Chromium's own
coverage byte is not the exact area either — its circle reads 207 where the area
is 241 — and it takes values `{16, 53, 143, 144, 191, 207, 240}` on shapes where
exact area gives `{7, 144, 147, 238, 240}`, so it is quantising and slightly
inflating. Two rules were tested and both are wrong: a 16-level quantisation of
the area, and a polygon of n chords at radius `3·k`. The remaining 94 are that
question, and they want their own phase with the sweep below as the oracle.

What the round does establish, and what the next phase can start from:

- the **composite** now agrees with Chromium given the coverage: for a fixed
  pixel the browser's alpha is exactly linear in `globalAlpha` (207, 187, 155,
  104, 52 at `α` = 1, 0.9, 0.75, 0.5, 0.25), and so is this engine's.
- `arc()` in Chromium is a **polygon**, not a conic: a circle drawn with four
  `bezierCurveTo` quarter arcs reads 191 at the same pixel where `arc()` reads
  207 and a 32-gon reads 255.
- the measurement harness for the next phase is
  `tools/watch/chrome.sh PAGE SCRIPT.js` against Chromium 158, with all
  instrumentation removed again — a per-case coverage dump is what made this
  round's numbers trustworthy. The page of 10 December (2,196 lines) and its
  scoring script live in `docs/probe-975/` (`h.html`, `h.js`, `h.chrome.txt`,
  `score.py`), so a later session does not have to rebuild them.

## What is still open

Chromium's redraw instability is real and is not modelled here: this engine
answers the same value however many times a canvas is drawn on, which is the
behaviour a deterministic engine should have. If a future differential ever
needs to compare against Chromium on a canvas that has been redrawn, it must use
a fresh canvas per case, and the finding says so.

The other blend modes (`multiply`, `screen`, `overlay`, the rest) are still
straight-alpha and were not measured in this phase; the same premultiplied
recasting is likely to be right for them, and they are a task of their own.

The read-back's exact-tie behaviour is Phase 954's store, not this composite:
at alpha 102, `round(1 × 255 / 102)` is 2.5 and Chromium reads **2**, while at
alpha 26, 127.5 reads **128**. No single half-up, half-even or Skia-style rule
fits all of them, which is why the three pair cases above stay where they are.

## The fifth round: the clip is sixteen levels, and a fast path hid it

Two defects, both measured against Chromium 158 on the 2,196-line page of
10 December, and both now fixed.

**An opaque shape under a partially-covering clip was not blended at all.** The
source-over fast path wrote a fully-covered pixel of a fully-opaque colour at
`globalAlpha` 1 straight into the store — and it did so *regardless of the clip*.
A blue rectangle inside a clip whose corner covers a quarter of the pixel read
`0,0,255,255` where the browser reads `128,128,255,255`; a clipped circle read
`0,0,255,7` at a pixel the browser leaves white. The path now asks the clip's
share as well. This is the third time a fast path in this file has hidden a new
feature, and the first time it hid one that lost lines the base tree had right.

**A clip's coverage is quantised to sixteen levels where a shape's is not.** On a
black ground with an opaque shape inside the clip, a clip edge at a fraction `f`
of a pixel reads `round(q * 255 / 16)` for `q = round_half_to_even((1-f) * 16)`:
sixteen levels, and the bytes 32, 48, 64, 112 and 128 are each made by *two*
quarter levels, which is the half-to-even tie-break and not area. A circle of
radius 3 clipped rather than filled reads 32, 64, 112, 207 on its rim where its
area is 29, 60, 110, 204. Fitted against all 64 values of `f = k/64`, the model
is exact; half-up, floor and truncation are each wrong at 8 or more of the 64.

The quantisation is applied where a mask becomes a clip, **not** in
`rasterize_paths_to_mask`, which is also the mask `clear_rect` walks: a cleared
rectangle is area.

### The page

| | lines | `main` | this tree | mended | lost |
| :--- | ---: | ---: | ---: | ---: | ---: |
| H, 10 December | 2,196 | 1,101 | **1,414** | 401 | 88 |

The clip quantisation alone mended 47 lines without losing one; the fast-path fix
recovered the six the clip fix had uncovered. Round four ended at 1,367 / 360 /
94, so this round is +47 right, +41 mended, −6 lost.

### What the 88 are

**The alpha byte is right in every one of them.** All 88 differ in colour only,
69 of them by at most two in a channel. That is the signature of a coverage that
is one or two levels out, not of a blend that is wrong — and it is the same
phenomenon on the other side of the fold.

Filled opaque white on black, Chromium's channel *is* the pixel's coverage. On
the shallow-slope triangle `1,1 7,2 3,7` Chromium's coverage is on the sixteen
grid (191, 128, 64 where `191 = round(11.98 * 255 / 16)`), while the exact area
under the same polygon is 198, 149, 43. The two disagree by up to **three
levels**, and Chromium's own two answers on the same shape disagree with it in
both directions. Forcing the sixteen grid onto every shape's coverage is
measurably not the answer: over the triangle's whole 8 by 8 it wins four pixels
and 35 of total error, and over the quadratic's it loses six of error. So the
grid is right for some primitives and not others, and this round does not claim
to know which. That is the next phase's question, and it is a coverage-model
question, not a composite one.

## The sixth round: the SVG arc, and two things it uncovered

Junco's note named a reftest that `main` passes and this branch failed:
`svg_shapes_paint_where_getbbox_says`, whose third assertion is the arc
`M20 100 A40 40 0 0 1 100 100` and the pixel at (60, 60) -- the top of the rim,
where `getBBox()` puts the box's edge. This branch painted it (3, 255, 3) and the
gate wants (0, 255, 0).

**The cause was not the composite.** Chasing it turned up two defects, neither of
them in the fold:

1. **The SVG renderer's arc was under-tessellated.** `SvgRenderer` flattened an
   arc at eighteen degrees a chord -- nine chords over a half circle -- so the
   polygon's top dipped 0.66 of a unit below the rim at the very point the
   assertion names, and the pixel was a third painted. Main passed the gate for a
   reason that is not repeatable by design: its rasteriser sampled four scanlines
   and simply missed the dip. Once the rasteriser measured the area honestly the
   shortfall showed. Two degrees a chord is now the step (720 segments at most),
   which puts the dip under a two-hundredth of a unit for any radius a page draws.

2. **A shape's coverage is quantised to sixteen levels, as a clip's is.**
   `round_half_to_even(cov * 16) * 255 / 16`, applied where a row's coverage
   becomes a byte. Measured on two shapes that disagree with area in opposite
   directions: at the tangent apex of the 40-unit arc the polygon covers 98.7% of
   the pixel and the browser paints it solid, and on the shallow-slope triangle
   the browser reads 191, 128, 64 where the exact area is 198, 149, 43. It is the
   grid, not the area, on both.

The chord count an arc is flattened to in **canvas** was also tried as a constant
of 32 and reverted: it changes no line of the two differential pages, and it makes
a large arc worse, not better. It is back to `12, 256` scaled by the radius, as
`main` has it.

The two differential pages are unchanged by this round -- 1,414 / 401 / 88 on the
2,196-line page -- because neither contains an SVG arc. What changed is that
`make render-conformance` passes: 77 of 78 pages match their reference pixels,
with the one recorded `KNOWN` failure accounted for.

## The seventh round: the clip's lerp rounds once, not twice

The 88 lost lines Junco measured on the page of 10 December are **18 distinct
pixel points**, not 88 defects -- 46 of them came from one case. Reading the
alpha and colour at each point separately, the largest group had the alpha right
in both engines and only the colour off by a little, which is the signature of a
rounding taken too early.

**The clip's lerp was rounding twice where the browser rounds once.** A triangle's
half-covered pixel under a half-covered clip is an exact `12.75` of green; the
clip can only take it to `6.4`, and `round(12.75 * 0.5)` is 6 where
`round(round(12.75) * 0.5)` is 7. Chromium reads 32 and the twice-rounded 7 reads
37. The same was true of the alpha: the clip lerped the *byte* 96 rather than the
exact 96.0, which is invisible there but not on every pixel.

The fix carries the blend's value as a float beside its byte, and lets the clip
lerp round once from that. Measured on the page: **LOST 88 to 48**, and then the
alpha half of the same change took it to 56 lost with total right answers
**1,455** where it had been 1,415 and `main` has 1,102.

Two things were measured and **not** kept, both recorded so they are not tried
again:

- taking the destination's channels as the store's bytes rather than its
  premultiplied value. It is tempting -- a layer drawn `rgba(200,100,50,0.5)`
  keeps 200 in the store, and dividing its premultiplied 100 back by 128/255
  gives 199, which is one short of the colour the page named -- but on the whole
  page it loses 199 lines for 48 gained.
- carrying the destination unrounded into the blend sum. It trades 15 lines mended
  for 54 broken.

What remains is 56 lines across 18 points, and they are not one rule: the
translucent-over-translucent triangles and quadratics want a destination the
store cannot hold, and the clipped ones want a clip share that varies with the
`globalAlpha` the page happens to use. This phase does not claim them.

## The eighth round: the byte-alpha premultiply is a trap

The seventh round left 56 lines, and the largest group of them is
`clip triangle then fillRect`, where a half-covered diagonal pixel reads 2 too
low in red. Chasing it produced a rule that *looks* right and is not, and the
negative result is worth recording because it is easy to re-derive.

**The rule that fits the clip family.** On `clip triangle then fillRect`,
Chromium's answers for `rgba(17,34,51,0.75)` are `19,35,50,96` at no
`globalAlpha`, `16,37,53,48` at 0.5 and `18,35,53,72` at 0.75. All three come
out exactly if the source byte is premultiplied by the **byte** alpha —
`34 * 191 / 255` is 25.47, which is 25 — where the exact float product
`34 * 0.75` is 25.5 and rounds to 26. A model built on that byte product
answers 114 of the family's 144 rows against Chromium's own oracle, where the
same model with the float product answers 103.

**Why it cannot ship.** Applied everywhere it costs the page 100 right answers
(1,455 → 1,355) and raises LOST from 56 to 92. The reason is that the gain and
the loss are on *different* prefixes, not different pixels: the plain
`triangle 0,0 8,0 0,8` wants the float product (`100,64,51,176`) and the
clipped one wants the byte product, and there is no property of the pixel that
separates them — `clip_share_of_pixel != 255` looks like it would, but a clip
that covers the pixel whole still takes the same branch, and gating on it
changed 296 lines and gained nothing (measured, 6,156 gated pixels in one run
of the page).

So the split is not "clipped versus not". The browser is not choosing between
two formulas on a property this code can see; it is rounding at a different
place in a pipeline this engine does not reproduce. Recorded here so the next
round does not spend itself on the same gate.

**What was kept:** nothing. The tree is back at `6c30b7f5`, and the page
scores 1,455 right, 409 mended, 56 LOST on the landing session's H page.

## The ninth round: the 56 split on the output alpha, and one of them is phase 975's own constant

The landing session returned the branch on the 56 lost answers, so this round
went at them family by family. Three things came out, and the third is the one
that matters.

**Most of the 56 are not round seven's fault.** Rebuilding round six and scoring
it shows 53 of the 56 were already lost there; round seven introduced three and
fixed thirty-five. The unclipped `triangle` and `quadratic` families were never
round seven's, which is why round seven's note could not account for them.

**One arithmetic change moves LOST 56 → 32 and cannot ship.** The byte split
(`round(src * sa)` plus `(dst_premul * (255 - sa) + 127) / 255`) is off by one on
the unclipped triangles and quadratics: a half-covered `rgba(17,34,51,0.75)`
under `globalAlpha` 0.5 over `rgba(200,100,50,0.5)` is an exact 68.916 of red,
the split gives 6 + 62 = 68, and Chromium's 100 needs 69. Rounding the float sum
once gets both rows of that family right and takes LOST to 32 — the triangle and
quadratic families mended outright, with only the clip families and `line 1 wide`
left. It was reverted because of the constant below, not because it is wrong on
that page.

**The two demands are incompatible, and the alpha says where the line is.** With
the float sum, phase 975's own finding fails:

| case | sa | dest premul | exact | split | float | Chromium |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| 975's case 0, blue | 26 | 5 | 9.588 | **9** | 10 | **9** |
| H page triangle, red | 96 | 100 | 68.753 | 68 | **69** | **69** |

Both pixels are fully covered. The first composites to an output alpha of 49,
the second to 176. Under 49 the byte split is right and the float sum is one
high; at 176 it is the other way round. So the grouping is by **output alpha**,
not by shape, colour or coverage — and it is the same threshold phase 975 was
built on: the note there records that straight alpha gave `114,68,52` for two
layers at alpha 0.1 and that the premultiplied, two-byte answer `114,68,47` is
Chromium's. That constant is 975's reason to exist, and the float sum contradicts
it.

**What is not known.** Whether phase 975's `114,68,47` was measured on the same
Chromium and the same fresh canvas as the H page's rows. If it was, a browser
keeps more precision than a premultiplied byte pair below some output alpha and
sheds it above, and that threshold is the thing to find — the float sum is then
only the high-alpha half of the rule. If it was not, the constant is wrong and
the float sum is right, and LOST 32 is free. This sandbox has no reference
browser (`tools/watch/chrome.sh` reports none), so it cannot be settled here.
The branch is left at round seven's arithmetic, which is what the landing
session measured: 1,455 right, 409 mended, 56 LOST.

### The grouping, seen from the clip side

The same split shows up a second way, from the clip's coverage rather than the
blend, which is why it is worth writing down: two independent dials land on the
same line.

A diagonal clip edge through a pixel is an exact half by geometry — the triangle
`0,0 8,0 0,8` cuts the pixels `3,4`, `4,3` and `0,7` at precisely 0.5 — and the
engine gives it a mask of 128. Chromium's answers are not what a mask of 128
produces. Taking that mask as 127 instead answers three of the five clip rows
exactly and none of the others wrongly:

| clip row | output alpha | mask 127 | mask 128 | Chromium |
| :--- | ---: | :--- | :--- | :--- |
| `rgba(200,100,50,0.5)`, `globalAlpha` 0.5 | 144 | **198,99,50,144** | 200,99,51,144 | **198,99,50,144** |
| `rgba(255,0,0,0.25)` | 144 | **211,78,39,144** | 213,76,39,144 | **211,78,39,144** |
| `rgba(200,100,50,0.5)`, `globalAlpha` 0.75 | 152 | 198,99,50,152 | **200,101,50,152** | **200,101,50,152** |

The two rows that want 127 have an output alpha of 144; the row that wants 128
has 152. That is the same shape as the blend table above, where 49 wanted the
two-byte split and 176 wanted the float. **Both dials move together with the
output alpha**, which is why neither is a coverage bug and neither is a rounding
bug on its own: the engine's error is that it rounds into 8 bits before it knows
the output alpha, and a browser that keeps more precision holds the fraction
until the end.

**The rule this suggests, for whoever can measure it:** carry the clip coverage
*and* the blend as exact floats, do the lerp, and round exactly once at the end —
but keep the two-byte split as a lower bound, and take whichever of the two is
nearer the unrounded result. That is a guess fitted to five rows, not a
measurement, and it is written here as the hypothesis the next round should test
rather than a rule to apply.

**Unchanged:** the branch is at round seven's arithmetic, 1,455 right, 409
mended, 56 LOST. The sandbox has no reference browser, so none of the constants
above could be confirmed against Chromium here; they are read from the landing
session's own rows.

### Settled: the constant stands, and round nine's 32 was not free

The question above is answered by this phase's own findings note,
`docs/findings/975-the-reference-that-changed-its-mind.md`, which records how
`114,68,47,49` was measured: **a fresh canvas per case**, after the phase had
already learned that Chromium changes its answer on the third draw. The note
puts the premultiplied model at 70 of 70 exact on that fresh canvas, zero delta.

That makes the two measurements comparable, and it settles the float sum:

| model | case 0, fresh canvas | |
| :--- | :--- | :--- |
| byte split, two bytes (shipped) | `114,68,47,49` | Chromium |
| float sum, round once (round nine) | `114,68,52,49` | **the straight-alpha bug this phase exists to fix** |

The float sum does not merely disagree with a constant, it reproduces the exact
wrong answer — `68,52` — that finding 975 was written about. Round nine's
LOST 32 was therefore not a free gain: it bought 24 lines on the H page by
putting back a defect the phase has a measured, documented reason to keep out.
The revert was right.

So the remaining 56 are **not** reachable by choosing between the two roundings,
and the output-alpha line observed in both tables above is not a threshold the
engine can act on by switching models. The browser is carrying a wider
intermediate than either model reproduces, and the two-byte split is the closer
approximation below the line while the float is closer above it — which is why
each dial preferred a different model at a different alpha. Reproducing that
needs a wider store or a deferred rounding, not a choice between two 8-bit
paths. That is a design change, and it is where this branch stops.

## The tenth and eleventh rounds: the destination's tenth of a count

The 56 losses were narrowed to **49** this round, and the three variants that got
there are worth keeping because each one bounds the next.

The tell was the landing session's own example row. The translucent triangle over
`rgba(200,100,50,0.5)` reads `100,64,51,176` in the browser and `99` from this
engine. Straight 100 at alpha 176 needs a premultiplied red of 69.02; the exact
blend is `17 * 0.374510 + 100 * 0.625490 = 68.916`, which rounds to 69, and the
premultiplied byte of the *destination* is what costs the tenth. Carrying the
destination unrounded is the fix, and where it may be carried is the whole
question:

| variant | LOST | right | mended | verdict |
| :--- | ---: | ---: | ---: | :--- |
| destination unrounded **everywhere** | 43 | 1,416 | 357 | 14 mended, **54 broken** — the triangle families' green goes two high |
| destination **and source** unrounded | **19** | 1,356 | 273 | breaks phase 975's `114,68,47,49` |
| destination unrounded, **clip lerp only** | **49** | 1,449 | 396 | 8 mended, 1 broken — taken |

The third is what ships: the clip's lerp takes `destination_premultiplied_exact`
while everything else keeps the byte, and the source still rounds into a byte,
which is what keeps `114,68,47,49` exact. All 956 suites pass.

**What that proves.** No single precision satisfies the page. Rounding the
destination away costs the clip rows; keeping it costs the unclipped triangles,
whose green goes two high. Rounding the source away is required by phase 975's
constant and costs the quadratic and triangle families, which want it exact.
Three different call sites want three different precisions, and the browser is
not choosing between them — it is carrying a wider intermediate than any
arrangement of 8-bit values reproduces.

The remaining 49 are `clip rect 0.5,0.5` 13, `quadratic` 9, `line 1 wide` 8,
`clip triangle` 6, `triangle 1,1 7,2 3,7` 6, the two big triangles 3 + 3, and
`rect as a path` 1. Every one of them needs the source unrounded, which is the
one change the phase's own measured constant forbids. **That is the boundary**,
and it is recorded here so the next round starts from it rather than rediscovering
it: closing these needs a wider store or a deferred rounding, not another
permutation of the byte paths.

## The twelfth round: the wider store, measured and refused

The landing session ruled (comment 7666031869) that a wider store is *"a phase
of its own ... it is tried like any other: nothing lost, and its time and memory
measured against `main`."* So it was built and measured.

**The store.** Four floats per pixel beside `ImageData::pixels` — red, green,
blue premultiplied 0..255, then alpha 0..255 — *and the bitmap word each entry
was made from*. The word is the safety property: every writer of the bitmap
(a blend, `clearRect`, `fillRect`'s bulk assign, `putImageData`, a path nobody
has audited) writes the word, so an entry whose word no longer matches the
bitmap describes a pixel that no longer exists. The read path compares them and
falls back to the byte, which is exactly `main`'s answer. A writer that forgets
the store cannot make it lie; it can only make it be ignored. The first attempt
at this (`m_precise_pixels` alone, with a canvas-wide validity flag) scored
**LOST 77** because the bulk writers left the store at zero and the next blend
read transparent black — the flag could not help, because the fast path
re-validates on the very next pixel. The tagged store fixes that by
construction: reads hit 91,692 times on the probe and missed 0.

**The result.** The exact store is *working* — a traced pixel's destination
reads 100.392 where the byte holds 100 — and it makes the page **worse**:

| variant | right | mended | LOST |
| :--- | ---: | ---: | ---: |
| r11 `bb8d468` (byte destination) | **1,449** | 396 | **49** |
| exact destination, fully covered pixels only | 1,345 | 315 | 72 |
| exact destination, partially covered pixels only | 1,363 | 339 | 78 |
| exact destination, both | 1,282 | 263 | **83** |

Each facet regresses **on its own**, so this is not two changes fighting. And
the direction is the opposite of what the boundary above predicted: a destination
that really was 100.392 would let the clipped triangle read 100 (Chromium's
answer), yet carrying 100.392 makes it read **102**. Chromium's destination
behaves as the **8-bit premultiplied byte**, not as a wider intermediate — so
rounding the destination into a byte is not a loss the browser avoids, it is what
the browser does. The tenth of a count that the earlier rounds kept chasing is
not the destination's precision being thrown away; it is this engine's own
rounding of the *source* landing on the other side of a tie.

**What it cost.** Measured on a 1600×1000 canvas (three 2.4-megapixel fills):

| | `main` | wider store |
| :--- | ---: | ---: |
| peak RSS | **32.3 MB** | **124.1 MB** |
| wall clock | 424–671 ms | 606–746 ms |

Sixteen bytes a pixel against four: **3.8×** the canvas's memory for a page that
scores 1,282 against 1,449. The `RasterBudget` accounting does not cover the
twin either, so a canvas at the budget limit would allocate four times its
allowance.

**Refused**, on the landing session's own terms: it loses 83 where the branch
loses 49, so it is not merely a phase that fails to improve — it is a phase that
regresses. The store's code and its three run logs were
in `.probe/` at `afd792d25`; the probe directory is out of the tree now
(`docs/probe-975/README.md`), and they are recoverable from that commit. The
boundary above is corrected: **closing the remaining 49
needs a deferred rounding or a wider source, not a wider destination.**

## The thirteenth round: the coverage, in time

The landing session (note 7712614594, 14 December) found the branch three to six
times `main`'s time on every path filled, stroked or clipped, and asked for the eight
coverage rows at no more than one and a half times `main`, with the H page and the
A–G page no worse than they are (51 lost, eight mended for each one lost).

**Where the time went.** Each row was cut into 64 sub-scanlines, every one tested
every edge of the path, and every covered pixel was added once per sub-scanline.
Three changes, in `src/render/Canvas2D.cpp`:

1. **Sixteen sub-scanlines, not 64.** The second round recorded that "sixteen,
   thirty-two and sixty-four scanlines all answer the same page; sixteen is kept",
   but the constant had stayed at 64. The code now says what the note says.
2. **`RowEdgeCursor`**: each row tests only the edges that reach it. The test on each
   sub-scanline is the same, so the crossings are the same.
3. **`RowCoverage`**: a pixel a span covers wholly is a run in a difference array, not a
   sum per sub-scanline. Only the two ends of a span are summed. The sums are still
   in units of 1/16, and the rounding is where it was.

**What it does to the answers.** Nothing measured. The H page is 1,449 right,
396 mended and 49 lost, the same as the head before this round, and no line moved
(all 2,197). The A–G page is 990 right, 227 mended and 2 lost, the same. The 956
suites pass, with the pin `114,68,47,49` unchanged. The stated gain and loss are
therefore the same as the head's.

**What it costs now.** Milliseconds, the median of three runs, on an idle machine
(`docs/probe-975/time.*.txt`, the script `docs/probe-975/time.js`):

| workload | `main` | head before | branch | branch / `main` |
| :--- | ---: | ---: | ---: | ---: |
| 40 circles of radius 400, translucent | 1350 | 4404 | 1288 | 0.95 |
| 40 circles of radius 400, opaque | 1034 | 4089 | 812 | 0.79 |
| 3,000 triangles on 64 by 64 | 367 | 1403 | 418 | 1.14 |
| 200 lines 5 wide stroked | 130 | 480 | 133 | 1.02 |
| a 2,000-segment path filled 20 times | 400 | 2276 | 304 | 0.76 |
| 40 clips to a circle, each with a `fillRect` | 1704 | 8118 | 1207 | 0.71 |
| 500 `arcTo` and bezier shapes, filled and stroked | 4802 | 20439 | 3693 | 0.77 |
| a clip and 2,000 small `fillRect`s under it | 14 | 82 | 20 | **1.43** |

All eight coverage rows are within the one and a half times asked. The worst is the
small clipped fills, at 1.43 on a 14 ms baseline, which is close to the line and
noisy at that size. The other rows are the ones the note asked about, which the
branch does not make slower than `main`.

**A correction to the record.** Earlier notes in this phase said that `main` and the
branch answered every cell of the coverage probe identically. That came from a binary
that was not `main`: a relinked copy of the branch. The true `main` is **120 of 128**
cells wrong against Chromium, and the branch is **88 of 128**, so the branch is closer
to the browser in this family, not the same as `main`. The fractional `fillRect` edge
is wrong on `main` and on the branch alike (4 of 10 lines right on each), so the branch
does not add to it. One line in the control probe (`clip x=3.5 a=0.5`, one unit out in
blue) is wrong on the branch and on the baseline head, and right on `main`; it is not in
the landing session's counts, and it is recorded in `docs/probe-975/README.md`.

The probe scripts and their outputs are in `docs/probe-975/`; the README there says how
to reproduce every number above.
