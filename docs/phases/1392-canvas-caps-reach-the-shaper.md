# Phase 1392: Canvas caps reach the shaper

Roadmap: Tier 1 fonts and Wave 1 Canvas text, via the Canvas portion of
[the caps task](../tasks/1349-small-caps-a-font-does-not-have.md).
[Finding 1392](../findings/1392-canvas-caps-never-reached-the-font.md).

`fontVariantCaps` was a validated, saved Canvas state but had no effect on
text. Canvas now sends the six CSS caps selections as existing OpenType feature
bits to the font shaper in its ASCII fast path and both directions of its
non-ASCII/bidi run path. `measureText`, `fillText` and `strokeText` share that
layout, including when a max width compresses the run; OffscreenCanvas uses the
same context. Existing `fontKerning`, ligature and script inputs are unchanged.
No synthetic caps are added when the chosen font lacks the feature.

## Verification

- `make -j2 suite SUITE=tests/suites/1392-canvas-caps-shape-text.cpp`:
  37 checks pass. The suite registers `tests/font/1349-caps.ttf`, whose six
  substitutions have distinct advances, and exercises all values, unchanged
  letters, separated runs, a right-to-left override, invalid assignment,
  save/restore, fill and stroke ink, maxWidth and both Canvas kinds.
- `TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1392-canvas-caps`:
  Chromium 158, 120 readings; baseline differs on 34, this change on 6,
  28 mended and **0 lost**. The trial forces layout before measuring so the
  engine registers the embedded face, and checks nonempty ink and the change
  in its right edge. Six remaining mixed-script readings differ in the
  fallback case; there is no new loss. Browser synthesis remains out of scope.

- `make -j2 test`: 1,219 engine suites and 114 cross-origin checks pass.
- `make -j2 conformance js-conformance dom-conformance url-conformance
  xml-conformance wpt diff-trees diff-xml` (run individually): all gates pass.
  JS is 1201/1203, WPT is 10135/10390 with no unlisted failures; XML
  differential compares 4,000 documents and 3,000 round-trip trees with zero
  unexpected differences. `diff-xml` required installing Python `lxml`.
- `make -j1 asan-build` followed by `make -j2 asan-suite
  SUITE=tests/suites/1392-canvas-caps-shape-text.cpp`: all 37 checks pass
  under ASan/UBSan. The first two-compiler build exceeded this sandbox's memory;
  building the sanitizer objects serially made the prescribed suite possible.
- `make fuzz` alone: pass, including 400 mutations, 400 pipeline runs, 2,400
  media mutations, 5,009 color inputs and 57 network cases plus 150 mutations;
  no findings.

The original fixture's feature shaping was independently checked against
HarfBuzz in Phase 1349. The unimplemented CSS raw feature tags and other
`font-variant` groups remain in the task, as does synthesized small caps.
