# Phase 808 — background-image paints its layers bottom to top

Task: row 52 of the Open tasks table's Still open — multiple background
layers ("the parser counts them; the painter paints the first"), plus the
border-box painting-area item the per-layer work subsumes;
`background-attachment` and the shorthand's position/size pairs remain open.
Agent Bittern. Finding 808 records the two things the phase found besides
the repair: a lowercased split that corrupts data URIs, and a background
that was marked propagated and painted nowhere.

## 1. What was wrong

The longhand stored one image — a url string or one of the three gradient
specs — beside a layer *count* the background-clip and background-origin
lists repeated against, and the painter painted that one image. A
`background-image` list of two or more pieces parsed its count and painted
the first piece only. The canvas took the colour and a linear gradient when
html or body propagated; a radial, conic or url background on html or body
was marked propagated and painted nowhere at all.

## 2. The change

- **`include/litebird/css/StyleResolver.hpp`**: a `BackgroundImageLayer` —
  a url string or one of the three gradient forms, `empty()` for `none` —
  and `ComputedStyle::background_layers`, CSS order, `front()` topmost. The
  four single-image fields are gone; `background_image_layers` still counts
  what the declaration named (empty layers included) for the clip and origin
  lists' repeat.
- **`src/css/StyleResolver.cpp`**: the longhand splits the value as written
  into comma pieces and parses each — a piece the grammar refuses makes the
  whole declaration invalid; the shorthand takes a layer list, the colour
  allowed only in the final layer; the hash covers the count and every
  layer.
- **`include/litebird/dom/Element.hpp`**: the Rare slot's single background
  image becomes one image per style layer.
- **`src/layout/LayoutTree.cpp`**: the loader resolves every `url()` layer
  (data URIs and the document image cache per URL, as before); the canvas
  propagation hands over the whole stack (§2.14.2).
- **`include/litebird/layout/LayoutBox.hpp`**: `RootBox::canvas_layers`
  behind a shared pointer — the byte budget (tests/suites/423) refuses a
  vector on every box.
- **`src/render/PaintCommand.cpp`**: both background-emission sites paint
  the layers bottom to top through the painter's source-over blend, each
  clipped to its own clip-list entry and each `url()` layer positioned in
  its own origin-list entry; the canvas emission paints the propagated
  stack, gradients over the whole canvas and tiles from the source box's
  area.

## 3. Verification

- `tests/suites/808-a-background-image-paints-its-layers-bottom-to-top.cpp`
  over the Phase 662 render harness: the order pin (a half-transparent top
  layer over a bounded disc — blue left, red right, and a reversed loop
  bites at the same pixel); a url tile under a gradient; `none` at both
  ends of the list painting nothing and still counting; the per-layer clip
  list showing the bottom layer's red in the padding ring the top layer's
  content-box clip leaves open; the shorthand's layer list, its
  colour-in-final-layer rule and its invalid-declaration refusal; the
  canvas radial reaching into the body's margin where the box paints
  nothing; and the single-layer pixels Phase 662 pinned, unchanged.
- **Bite proof**: reversing the emission loop's direction fails the suite
  at the order pin — the disc's red bleeds over the top layer.
- **Reftests**: the landing run caught the canvas layer loop painting top
  first (the opaque bottom layer covered the translucent top one) through
  `background-attachment-margin-root-001/002` — pairs that had only agreed
  before because both sides collapsed to solid black under the old
  single-layer shorthand; with the loop bottom-to-top they pass with both
  layers real, and four multiple-background pairs the ledger recorded as
  failing (`background-image-002/-004/-006`,
  `scroll-positioned-multiple-background-images`) now pass genuinely —
  `make reftests-write` removed exactly those four entries: 333 pairs agree,
  0 regressions.
- `make -j2 test`: **809 engine test suites passed**; Phases 662, 748, 787,
  797 and 798's paint suites among them, their single-layer pixels
  unchanged.
- Canvas pixel oracle: `make render-conformance` **45016/45016 agree**;
  conformance 1973/1973, js 1154/1158, dom 678/678, url 1188/1188, xml
  1718/1718, wpt 9570/9824 with 0 unlisted, diff-trees 1500/1500,
  diff-xml 3000/3000, docs + numbers clean.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

`background-attachment` beyond the default and the shorthand's
position/size pairs — row 52's remains. `background-clip: text` still
paints the padding box; per-layer position, size and repeat (the
single-value fields apply to every layer) ride on a later phase.
