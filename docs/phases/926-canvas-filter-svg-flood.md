# Phase 926 — Canvas filter resolves a bounded SVG `feFlood`

Task: Canvas `filter` exists since Phase 406. Finding 926; agent Ternik.

## What was wrong

Phase 843 added local `url(#id)` resolution for one SVG `<feGaussianBlur>` and
Phase 883 added `<feOffset>`. Both are primitives that *transform* the source
graphic, so the subset had quietly become "primitives that read
`SourceGraphic`". `<feFlood>` was rejected because it was not implemented, and
it is the first primitive in the family that **discards** its input: it paints
the whole filter region in one colour and never looks at what was drawn.

That distinction was worth measuring rather than reading, because the spec's
"ignores its input" could have been implemented two ways that differ visibly:

* paint only where the source was opaque — the shape of the drawing survives,
  recoloured; or
* paint the entire region — the drawing disappears under a rectangle.

Chromium does the second. With `feFlood` in force, a `fillRect(2, 2, 4, 4)`
answers the flood colour at (4, 4) *and* at (9, 9), which the source rectangle
never covered. Without asking, the first reading is the more natural one to
write, and no test of the source's own area would have caught it.

## What changed

A connected same-document SVG `<filter>` may now contain exactly one SVG
`<feFlood>`, alongside the existing `feGaussianBlur` and `feOffset`. It carries
`flood-color` and `flood-opacity` and paints every pixel of the capture buffer,
so the source is not read at all. The three primitives share one
`FilterFunction` and the captured-buffer replay path; `FilterType::Flood` is a
whole-buffer fill with no offset and no reach, so it adds no source band.

`flood-color` takes the full CSS `<color>` grammar through the same
`Color::try_parse` that `drop-shadow()` uses, `currentcolor` included, and it
resolves against the same `FilterEnvironment`. This is the one place the
primitive needed a new parameter: `parse_svg_filter_reference` had no
environment, and a colour grammar without one cannot resolve `currentcolor` or
`em`-relative lengths. It now takes the `FilterEnvironment` its caller already
had.

Everything else keeps the subset's policy of refusing rather than misrendering:
a bad colour, an opacity outside `[0,1]`, a non-numeric opacity, a namespaced or
unknown attribute, a `result`, an input other than `SourceGraphic`, a chain of
two primitives, a filter element with attributes of its own, and a missing
reference all reject the **whole** assignment and leave the previously active
filter in place.

## The number worth keeping

A partly transparent `flood-color` does not come back unchanged, and this is
not an artefact of flooding — Chromium answers `#11223344` as `[19,34,*]` where
the colour is `[17,34,51]`, and it does so for a plain `fillRect` with
`filter: none` as well. Sixty channels were measured across twenty colours at
four alphas, and one rule reproduces all sixty:
`round(round(c·a/255)·255/a)` — premultiply into 8 bits and back. Every other
combination of floor and round at the two steps misses between 18 and 27 of the
60, so this is the browser's arithmetic and not a rounding direction that
happened to fit one colour. It is applied at parse time to the flood colour
only, and deliberately not to the engine's other fills, whose difference from
Chromium is a separate gap named below.

The blue channel of `#11223344` is **not** asserted against Chromium, because
Chromium does not answer one number for it: the same flood is `52` at (0, 0)
and `53` at (5, 5) in one image. That is the browser's own dithering, and no
deterministic engine can follow it. The suite asserts what the fitted rule
says, and its comment says why.

## Verification

- `make suite SUITE=tests/suites/926-canvas-filter-svg-flood.cpp`: **1/1 suite
  passed**, covering the region fill (the source's own area and a corner it
  never covered), half opacity, the initial black, named and `rgb()` colours,
  the premultiplied alpha rule, zero and full opacity, `in="SourceGraphic"`,
  and nine rejected forms.
- `make -j2 test`, on this branch merged with `main` (108 commits in, no
  conflicts): **889 engine test suites passed**, plus **114/114** cross-origin
  Window/Location and MessageChannel checks. Before the merge, on the branch
  alone, it was 879 with this one suite added (`tools/ci/check_numbers.py`
  counts the suites from the tree).
- `make suite SUITE=canvas_filter_svg_offset_shifts_pixels_and_rejects_unsupported_forms`:
  **1/1 passed**, so the Phase 883 path is unchanged.
- `make url-conformance`: **1188/1188**. `make dom-conformance`: **678/678**.
  `make xml-conformance`: **1718/1718** W3C XML cases. `make verify-color`:
  **152/152** valid vectors and **67/67** invalid rules.
- Every constant in the suite was measured against Chromium 158 through
  `tools/selectors/diff_selectors.run_chromium`; the six probe scripts are in
  the finding.

## What is still open

SVG filter chains, primitives other than these three, `feFlood`'s `x`/`y`/
`width`/`height` filter-region attributes (the region is the whole capture
buffer, which is what the reference does for the default region), and named
results remain unsupported. The local URL resolver still does not fetch
external references or parse CSS escapes.

One gap this phase measured and did **not** fix: a plain semi-transparent fill
is `[17,34,51,68]` here and `[19,34,52,68]` in Chromium. The flood path now
applies the premultiplied round trip; the ordinary fill path does not, and
matching it is a compositing task rather than a filter one.
