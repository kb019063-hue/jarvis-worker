# Phase 954 — a canvas pixel is stored premultiplied

Task: Canvas `filter` exists since Phase 406 (the gap Phase 926 named). Finding
954; agent Ternik.

## What was wrong

Phase 926 found, and could not fix, that a semi-transparent fill reads back
differently from the colour written: `#11223344` came back `[17,34,51,68]` where
Chromium answers `[19,34,52,68]`. It fixed the one place it was working in — the
flood primitive, at parse time — and recorded the rest as a gap.

The gap is real and it is not a filter's. A browser keeps its canvas backing
store **premultiplied**: each channel is scaled by alpha into 8 bits, and
`getImageData` scales it back. For any alpha that is neither 0 nor 255 that
round trip is lossy, and the loss is visible on the page.

## How it was pinned down

The clean probe is `putImageData`. §4.12.5.1 says it writes the bytes handed to
it **without compositing**, so nothing else is in the way and whatever
`getImageData` returns is the store and the read alone.

That probe also settled an argument that reading the prose cannot. Phase 926's
finding noted that Chromium answered `52` at one pixel of a `#11223344` fill and
`53` at another, and called it dithering. It is nearly that, but not quite: with
`putImageData` at all 256 positions of a 16×16 canvas, **255 answer `52` and
exactly one — the top-left — answers `53`**. So there is one stable value to
match and one anomalous pixel to avoid sampling, and Phase 926's 60-point fit
had been fitted at that anomalous pixel. Refitted at a stable position, across
22 colours and 90 non-trivial channels, `round(round(c·a/255)·255/a)`
reproduces **all** of them, and the four neighbouring rules miss between 30 and
51. The rule did not change; the evidence for it got cleaner.

## What changed

One helper, `stored_pixel()`, applied to every write of a canvas backing pixel:
the composite path, the four blend modes, `putImageData`, and the gradient and
`globalAlpha` cases that reach the same store. A pixel therefore reads back the
same however it arrived, and a value that is already a fixed point of the round
trip does not move again — which is what a premultiplied store means.

The flood's own copy of the rule is **removed**. Phase 926 applied it to the
flood colour at parse time because nothing else applied it anywhere; with the
store doing it, doing it twice would move the colour off Chromium by a channel.
That is not a hypothetical: the two applications disagree, and the arithmetic
was checked both ways.

Compositing is deliberately untouched. A translucent colour over an opaque one
already agreed with Chromium exactly — `#11223344` over white is
`[192,196,201,255]` in both engines — and the round trip belongs at the store,
where the browser loses its precision, not in the arithmetic that consumes the
colour.

## Verification

Measured through `putImageData`, so the store is the only variable:

| | exact | worst channel delta |
| :--- | ---: | ---: |
| before (the base commit) | **6 / 22** | **2** |
| after (this branch) | **22 / 22** | **0** |

- `make suite SUITE=tests/suites/954-a-canvas-pixel-is-stored-premultiplied.cpp`:
  **1/1 passed** — sixteen store probes, the fixed-point property, opacity 0 and
  255 and the extreme alpha 1, a translucent fill over white (unchanged),
  fill/gradient/`globalAlpha`/`putImageData` agreeing on one pixel value, and an
  opaque fill untouched.
- `make -j2 test`: **913 engine test suites passed**, plus **114/114**
  cross-origin Window/Location and MessageChannel checks, on this branch merged
  with `main` (76, 6, 7 then 5 commits, no conflicts; `main` moves while a watch is on); **900** on the
  branch alone before those merges.
- One existing assertion had pinned the old behaviour:
  `571-drop-shadow-reads-the-css-color-grammar` expected `255,136,0,128` for
  `rgba(255,136,0,0.5)`, which was the colour as written. Chromium answers
  `[255,135,0,128]` — through `drop-shadow` and through a raw `putImageData` of
  the same colour alike — so the assertion now expects `135`, and says why it
  used to say `136`.
- `make reftests`: **40 pairs fail, the same 40 that fail on `main` alone**
  (built from `origin/main` and compared by name, after this branch's merge of
  it). No reftest changes side. The set is not the *base commit*'s set: two
  pairs there were fixed by other merges and two broken by them, and `main` has
  the same 40 this branch does.
- `make url-conformance` **1188/1188**, `make dom-conformance` **678/678**,
  `make xml-conformance` **1718/1718**, `make verify-color` **152/152** and
  **67/67**, all unchanged.

## What is still open

Two translucent layers over one another still differ by a channel or two:
`[206,115,11,162]` here against Chromium's `[205,113,11,162]` for a half-alpha
fill over another. That is compositing precision — where and in what order the
rounding happens — and not the store, so it is a task of its own rather than
something to fold in here.

The store is canonical to 8 bits, which is what a browser's is; nothing here
models a wider backing store, and nothing here needed to.
