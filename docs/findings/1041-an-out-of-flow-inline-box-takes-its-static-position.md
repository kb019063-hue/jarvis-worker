# Finding 1041 — the inline pass discarded an out-of-flow box's static position

**Status: closed in Phase 1041.** Task 873's paint and line-splitting
symptoms were fixed earlier in Phase 940. The remaining symptom was that a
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
style resolver also remembers the original outside level before blockification,
including `inline-flex`/`inline-grid`, whose inner Flex/Grid type is shared with
the block-level form. If such a marker is the only inline child, the parent
still runs an IFC, allowing an empty hypothetical line to use a local or
inherited float intrusion.

Lander's generated comparison found that applying this line path to every
out-of-flow box displaced block-level boxes from the block-flow static point.
Normalization now leaves a block-level marker as a sibling for `layout_block`
to record its cursor, without breaking the anonymous inline run around it; when
the parent stays an IFC, the collector skips the block-level marker and preserves
the existing containing-block fallback. Only an originally inline-level box
uses the line pen. The resolved point is stored relative to the static parent's
content origin; an inline parent uses its owning inline-formatting context's
origin because it has no single line-fragment origin.

The out-of-flow resolver reads the saved x or y only when that axis has no
stated inset. The block path still records the same y cursor and a zero x
offset. `static_offset_x` reuses the `LayoutBox` float-band y-offset slot for
out-of-flow boxes, keeping `sizeof(LayoutBox)` at **392 bytes**, below the
existing 400-byte guard.

## Verification

- `make -j2 suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  one focused suite passed. It covers moved parents, both explicit insets,
  nested inline content, wrapped trailing whitespace, a tall line before
  `<br>`, a float-wrapped anonymous run, an inline-only empty IFC with a local
  float, block-level boxes with alignment/indent/words/floats, an `inline-flex`
  control, and DOM geometry.
- `make -j2 suite SUITE=tests/suites/774-absolutely-positioned-boxes-with-no-offsets-take-their-static-position.cpp`:
  the existing block-flow suite passed.
- `make -j2 all`: build complete; the size probe reports 392 bytes.
- With `origin/main` at `79575bfcd` as the baseline and Chromium 158,
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/auralis-watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/layout/1041-inline-static-position`
  asks six line positions: main differs on five; the change mends all five,
  **LOST 0**. The explicit-inset control is unchanged at `7,9`.
- The full Lander-generated page (7,604 cases, 30,417 output lines), on
  `main` `58d2b05` with Chromium 158, now reports 1,452 mended and **LOST 0**.
  All 1,452 mends are in the 3,516 inline-level cases (712 correct on main,
  2,164 with the fix). In 4,088 block-level cases, both main and the fix match
  974; none of the block-level positions are regressed.
- `tests/layout/1041-empty-inline-static-position` asks five more: main differs
  on three, the change mends the same-block and direct-sibling float cases, and
  **LOST 0**. The one remaining difference is the nested-float propagation
  boundary described below; the empty no-float case and explicit `7,9` control
  match Chromium.
- `make -j2 asan-suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  passed under AddressSanitizer and UndefinedBehaviorSanitizer.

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
