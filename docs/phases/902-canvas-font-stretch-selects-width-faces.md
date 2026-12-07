# Phase 902 — Canvas `fontStretch` selects faces by width

Task row: **Canvas text styles exist since Phase 417** (row 90 of the roadmap's open tasks).

## 1. What was wrong

Canvas 2D already stored `fontStretch`, exposed its nine keywords, and included it
in save/restore and reset. The value stopped at the state object: Canvas text
measurement and painting asked `FontRenderer` for a face using only family,
weight and slant. `FontRenderer` read `OS/2.usWeightClass`, but did not retain
`OS/2.usWidthClass`, so a family containing condensed, normal and expanded
faces had no width information with which to answer the Canvas request.

Consequently, `measureText()` and `fillText()` used the same face for every
`fontStretch` keyword. The property read back correctly but did not affect the
selected face or its advances.

## 2. What changed

- **`TrueTypeFont::Names` and `FontRenderer::FaceEntry`** — read and retain
  `OS/2.usWidthClass` for installed font files. Values 1–9 correspond to the
  nine CSS stretch classes; absent or invalid metadata defaults to class 5
  (`normal`).
- **`FontRenderer::pick_face`** — accept the requested width class and perform
  CSS Fonts' directional width search before style and weight matching. At or
  below normal, narrower classes are tried before wider classes; above normal,
  wider classes are tried before narrower ones. The selected class is kept
  through coverage-member matching.
- **Font measurement, shaping, metrics, raster glyph lookup and drawing APIs**
  — carry the width class, including it in the unshaped glyph cache key.
  Shaped glyphs retain their chosen face, so Canvas's measurement and painting
  use the same width-aware selection.
- **`CanvasRenderingContext2D::layout_text`** — map the nine `fontStretch`
  keywords to classes 1–9 and pass the class to shaping and font metrics. Both
  `measureText()` and the Canvas text painter use this shared layout path.
- **`tests/suites/902-canvas-font-stretch-selects-width-faces.cpp`** — add a
  standalone suite that edits temporary copies of a small font fixture to make
  classes 3, 5 and 7 distinguishable by advance. It checks all nine keywords,
  the directional boundary choices, measured advances, painted pen movement,
  save/restore, reset and invalid assignment.

No face is geometrically scaled: matching selects a static face whose width
class best answers the request.

## 3. How it is verified

- `make -j1 suite SUITE=tests/suites/902-canvas-font-stretch-selects-width-faces.cpp`
  → **Canvas font-stretch: 61 checks passed** (OS/2 width classes, directional
  matching, measurement, paint).
- `make -j2 all && make -j2 test` → **`build/litebird` completed; all 871 engine
  test suites passed**, followed by 114/114 cross-origin checks.
- `make -j2 asan-suite SUITE=tests/suites/902-canvas-font-stretch-selects-width-faces.cpp`
  → the same **61 checks passed** under ASan/UBSan.
- `make -j2 fuzz` → all seven fuzz targets completed with **0 findings**.

## 4. What is still open

- CSS `font-stretch` has not been carried through the style cascade and layout;
  this phase is the Canvas 2D `fontStretch` state only. The CSS
  `@font-face` `font-stretch` descriptor is also not modeled, so registered
  webfonts retain the registry's normal-width default in this change.
- `fontVariantCaps` face selection, per-character spacing inside ligatures, and
  the ligature part of `textRendering: optimizeSpeed` remain separate items in
  the existing Canvas text-styles task.
