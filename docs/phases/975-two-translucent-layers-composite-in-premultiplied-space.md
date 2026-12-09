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
- `make -j2 test`: **932 engine test suites passed**, plus **114/114**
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
