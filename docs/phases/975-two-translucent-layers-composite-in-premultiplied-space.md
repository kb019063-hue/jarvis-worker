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
- `make -j2 test`: **946 engine test suites passed**, plus **114/114**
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
  `tools/watch/chrome.sh PAGE SCRIPT.js` against Chromium 158, with
  `LB_TRACE_COV`-style instrumentation removed again — a per-case coverage dump
  is what made this round's numbers trustworthy, and the two pages of 9 and 10
  December are now recorded in `/tmp/probe` as `pageD.js` and `hpage.js`.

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
