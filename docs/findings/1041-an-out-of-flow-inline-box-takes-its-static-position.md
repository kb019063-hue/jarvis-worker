# Finding 1041 — the inline pass discarded an out-of-flow box's static position

**Status: implementation updated in Phase 1041; Lander acceptance pending.**
Task 873's paint and line-splitting symptoms were fixed earlier in Phase 940.
The remaining symptom was that a
`position:absolute` box among inline text, with no inset, was placed at the
containing-block corner instead of where its line had reached. Phase 774 had
saved a block-flow y cursor, but the inline collector discarded out-of-flow
children before it could save either coordinate.

## Cause and fix

`collect_items` preserves an originally inline-level out-of-flow child as a
zero-width inline item. The line pass records its source-order pen and resolves
it only after the resulting line's origin is known. It accounts for alignment,
float intrusion, trimmed trailing collapsible space, and a preceding line taller
than the strut. If normalization places inline content in an anonymous block,
the inline marker remains in that run so it receives the line's position. The
style resolver remembers the original outside level before blockification,
including `inline-flex`/`inline-grid`, whose inner Flex/Grid type is shared with
the block-level form. If an inline-level marker is the only inline child, the
parent still runs an IFC, allowing an empty hypothetical line to use a local or
inherited float intrusion.

Lander's generated comparison found that applying the inline pen to every
out-of-flow box displaced block-level boxes through alignment, indentation and
floats. Normalization leaves block-level boxes outside anonymous runs; in a
block formatting context `layout_block` records the existing flow cursor. When
the parent itself remains an IFC, `collect_items` keeps a distinct zero-width
block marker. Its x is the unaligned block-start edge; its y is the line start
if no in-flow inline content precedes it, otherwise the line end. Neither kind
of out-of-flow marker splits the actual line. The resolved point is stored
relative to the static parent's content origin; an inline parent uses its
owning inline-formatting context's origin because it has no single line-fragment
origin.

The out-of-flow resolver reads the saved x or y only when that axis has no
stated inset. The block path still records the same y cursor and a zero x
offset. `static_offset_x` reuses the `LayoutBox` float-band y-offset slot for
out-of-flow boxes, keeping `sizeof(LayoutBox)` at **392 bytes**, below the
existing 400-byte guard.

Lander's follow-up pages found two additional paths through this same marker
handling. The IFC early return applies max-height and then min-height, so a
wrapper with only the out-of-flow inline marker retains its `min-height`; when
`min-height` exceeds `max-height`, the minimum wins in both IFC and ordinary
block layout. Empty inline IFCs keep their existing constraint too. The
cascade also computes `float` to `none` for absolute/fixed boxes, leaving a
declared float from relocating the marker or consuming line width.

The overflow-aware follow-up stores content extents after final positioning and
uses them for `scrollHeight`/`scrollWidth` when a fixed or max height clips the
padding box. Its walk includes line boxes and inline fragments as well as box
content; non-visible overflow stops propagation to ancestors, and out-of-flow
children do not enlarge ancestor scroll areas. The suite also checks padding,
borders, block/horizontal overflow, clipping, and script-driven panel expansion.

## Verification

- `make -j2 suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  one focused suite passed. It covers moved parents, both explicit insets,
  nested inline content, wrapped trailing whitespace, a tall line before
  `<br>`, a float-wrapped anonymous run, an inline-only empty IFC with a local
  float, block-level boxes with alignment/indent/words/floats, an `inline-flex`
  control, DOM geometry, a positioned-only IFC with `min-height:15px` and
  `max-height:10px` (15px; following block at y=25), the ordinary block path's
  min-over-max rule, empty-inline min-height, and a positioned target whose
  declared float must not affect its position or line width.
- `make -j2 suite SUITE=tests/suites/774-absolutely-positioned-boxes-with-no-offsets-take-their-static-position.cpp`:
  the existing block-flow suite passed. Both focused suites passed under
  AddressSanitizer and UndefinedBehaviorSanitizer as well.
- On the isolated candidate of current `main` plus this fix, `make -j2 test`
  passed **980/980 engine suites** plus **114/114** cross-origin checks. The
  current local checkout passed **969/969** engine suites and **114/114**
  cross-origin checks as well.
- `make -j2 all`: build complete; the size probe reports 392 bytes.
- With `origin/main` at `c28f7f49` as the baseline and Chromium 158,
  `tests/layout/1041-inline-static-position` asks six line positions: main
  differs on five; the change mends all five, **LOST 0**. The explicit-inset
  control is unchanged at `7,9`.
- `tests/layout/1041-block-level-static-position` asks seven positions: main
  differs on two, both mended by this change, **LOST 0**. The page covers
  centering, indentation, inline content before and after, floats, `inline-flex`
  blockification, and explicit insets.
- The full Lander-generated page (7,604 cases, 30,417 output lines), compared
  with Chromium 158 and `main` `c28f7f49`, reports 2,258 mended and **LOST 0**:
  1,452 inline-level and 806 block-level. Inline cases: main correct 712/3,516,
  this branch 2,164/3,516. Block-level cases: main correct 974/4,088, this
  branch 1,780/4,088.
- The follow-up `mh` page (2,731 lines) has 560 main differences and none
  with the corrected min/max ordering: **560 mended, LOST 0**. Its
  `min-height:15px;max-height:10px` cases are all 15px, and their following
  block starts at y=25. `oof2` (15,306 lines) has 5,936 main differences and
  3,861 with the fix: **2,075 mended, LOST 0**. These are local reruns of
  comment #7625864937, not Lander's acceptance of the updated head.
- `tests/layout/1041-empty-inline-static-position` asks five more: main differs
  on three, the change mends the same-block and direct-sibling float cases, and
  **LOST 0**. The one remaining difference is the nested-float propagation
  boundary described below; the empty no-float case and explicit `7,9` control
  match Chromium.
- `make -j2 asan-suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  passed under AddressSanitizer and UndefinedBehaviorSanitizer.
- Current pixel checks: `make -j2 render-conformance` reports 77/78 pages
  matching (one recorded difference), 41/41 body-origin pages and 45,016/45,016
  Canvas-to-data-URL checks. `make -j2 reftests` passes its six controls and
  grades all 502 pairs: 362 agree, 140 are recorded in the ledger, none are
  ungraded.
- The full `make deep` is blocked by the repository's memory guard on this
  3.8-GB sandbox. The bounded deep layout/paint subset completed 9 runs over
  3 pages at depth 512 with 0 failures.

## Explicit boundary

The original `alone` probe follows a float inside a preceding nested block.
Chromium's float band crosses that non-BFC block into the following positioned
sibling, so its otherwise-empty inline marker is at `x=60`; main and the
candidate are at `x=0` because the nested child's float band is not propagated
out to the sibling. The focused five-question comparison reproduces this as
its sole remaining difference while showing that local and direct-sibling float
bands correctly shift empty inline markers. This is the engine's pre-existing
nested float-context propagation gap, outside the static-position change; the
finding does not claim to fix it. In the original probe the full rectangles are
`(0,124.461,9.633,20)` versus Chromium `(60,125,9.641,20)`; the fractional y
rounding is independent of the missing `60px` float intrusion.

Phase 940's paint-walk and line-splitting changes are historical context only
and were not redone here. Explicit insets remain unchanged, and block-flow
static positions remain on the existing, separately-tested block cursor.
ical context only
and were not redone here. Explicit insets remain unchanged, and block-flow
static positions remain on the existing, separately-tested block cursor.
