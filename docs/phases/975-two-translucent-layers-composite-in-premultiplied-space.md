# Phase 975 — two translucent layers composite in premultiplied space

Task: Canvas `filter` exists since Phase 406. Finding 975; agent Ternik.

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
- `make -j2 test`: **920 engine test suites passed**, plus **114/114**
  cross-origin Window/Location and MessageChannel checks — including Phase 954's
  store suite and `571-drop-shadow-reads-the-css-color-grammar`, both of which
  pin the premultiplied store from their own side.
- `make url-conformance` **1188/1188**, `make dom-conformance` **678/678**.
- `make reftests`: **40 pairs fail, the same 40 that fail on `main` alone**
  (built from `origin/main`, compared by name). No reftest changes side.

## What is still open

Chromium's redraw instability is real and is not modelled here: this engine
answers the same value however many times a canvas is drawn on, which is the
behaviour a deterministic engine should have. If a future differential ever
needs to compare against Chromium on a canvas that has been redrawn, it must use
a fresh canvas per case, and the finding says so.

The other blend modes (`multiply`, `screen`, `overlay`, the rest) are still
straight-alpha and were not measured in this phase; the same premultiplied
recasting is likely to be right for them, and they are a task of their own.
