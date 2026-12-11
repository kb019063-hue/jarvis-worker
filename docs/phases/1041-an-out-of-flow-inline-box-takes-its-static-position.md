# Phase 1041 — an out-of-flow inline box takes its static position in the line

Task 873's remaining defect was the inline counterpart to Phase 774's block
cursor. CSS 2.1 §§10.3.7 and 10.6.4 place an absolutely positioned box with an
`auto` inset at its static position. `layout_block` already saved a block
child's vertical flow cursor, but `collect_items` returned immediately for an
out-of-flow child in an inline formatting context. There was no line position
to read later, so the resolver used the containing-block corner on both axes.
The line in Task 873 had the span at `(56, 8)` and the positioned box at the
corner instead.

## What changed

**The inline collector retains a zero-width marker for inline-level boxes.**
`InlineItem::OutOfFlow` keeps an originally inline-level box at its source-order
position without creating a fragment, taking space, changing line metrics, or
entering paint. Block-level out-of-flow boxes do not enter the inline item
stream. Whitespace collapsing looks past inline markers, so they do not
duplicate or erase a collapsed space. During line breaking, an inline marker
records the current line and pen; after text alignment, float intrusion and
bidi placement settle the line, it takes the line's final origin plus that pen.
A marker whose line has no fragments uses the completed line heights before it.
A trailing collapsible space trimmed at line finish is removed from a marker's
pen too.

**The record is relative and supplies both axes.** The later out-of-flow pass
reads the static parent's then-current content origin, so an ancestor may move
after the line was laid out. An inline parent has no single fragment origin;
its saved origin is the inline formatting context's origin, while the recorded
offset keeps the marker at its actual line position. The resolver uses this
point only on axes whose inset is `auto`; specified insets still take their
existing branches. The block path records `x = 0` with its existing `y` cursor,
so block-flow static positioning remains unchanged.

`LayoutBox` already has a 400-byte limit. Two independent new floats would have
crossed it, so `static_offset_x` shares the float-band-offset slot in an
anonymous union: out-of-flow boxes use that slot for the static x offset, and
in-flow boxes use it for the inherited float-band y offset. The out-of-flow
layout path uses a zero band offset. A C++20 size probe reports `sizeof(LayoutBox)
== 392`, still below both existing `< 400` guards.

**Anonymous inline runs keep only inline-level markers.** When block-child
normalization wraps inline siblings in an anonymous block, an adjacent
inline-level out-of-flow box stays inside that run as a marker (including before
a run after a block). It remains out of flow, but the run's line can now account
for text alignment and a float's intrusion instead of falling back to the block
cursor.

**Block-level boxes keep the block-flow static point.** Lander's full generated
page caught that retaining every out-of-flow box as an inline marker moved a
block-level `div` or blockified `span` with `text-align`, preceding inline
content, `text-indent` and floats. During normalization, a block-level marker now
stays as a sibling for `layout_block` to record its existing flow cursor; the
anonymous inline run on either side remains connected, so the marker still does
not split the line. If the parent stays an IFC without block-flow siblings, the
inline collector skips the block-level marker and leaves the existing
containing-block fallback intact. Thus only declared inline-level boxes use the
line pen; block-level boxes no longer inherit the line's alignment, indent or
float intrusion.

**Blockification preserves the original inline level for an empty line.** The
cascade blockifies `position:absolute`/`fixed` inline boxes to `display:block`
(Phase 940). `ComputedStyle::out_of_flow_was_inline_level` preserves that
pre-blockification distinction, including `inline-flex`/`inline-grid`, which
share their inner Flex/Grid enum values with block-level forms. If the marker is
the only inline child, `establishes_ifc` still runs the inline pass, which can
locate its zero-width hypothetical line against a local or inherited float band.
A block-level out-of-flow child by itself does not make the parent an IFC, so
its existing block cursor remains intact.

## Verification

- `make -j2 suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  one suite passed. It checks a centered line in a parent moved after layout,
  explicit `left`/`top`, a nested inline parent, a marker before a wrapped word
  after a collapsed space, a tall line ended by `<br>`, a float-wrapped
  anonymous run, an out-of-flow inline child alone on a float-intruded empty
  line, block-level boxes with alignment/indent/words/floats, an `inline-flex`
  control, and DOM geometry.
- `make -j2 suite SUITE=tests/suites/774-absolutely-positioned-boxes-with-no-offsets-take-their-static-position.cpp`:
  the existing block-flow static-position suite passed.
- `make -j2 all`: build complete. `sizeof(LayoutBox)` is 392 bytes.
- With a baseline binary from `origin/main` at `79575bfcd` in
  `$WATCH_STATE/pm/litebird`, run
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/auralis-watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/layout/1041-inline-static-position`.
  Chromium 158 and the candidate answer all six position questions alike;
  main differs on five, the candidate mends five, and **0 are LOST**. The five
  mended points are the centered/moved-parent inline (`155,0` relative to its
  line), a nested inline (`125,0`), a wrapped line after trimmed space (`48,0`),
  a float-intruded line (`99,0`), and an RTL line (`271,0`). The explicit-inset
  control stays `7,9` on main and with the change.
- The full Lander-generated `oof` page (7,604 cases, 30,417 output lines),
  compared with Chromium 158 and `main` `58d2b05`, now reports **1,452 mended,
  LOST 0** (main differs on 13,724 lines; this branch differs on 12,272). All
  1,452 mends are inline-level: among 3,516 inline/inline-block/inline-flex
  cases, main matches 712 and this branch 2,164; no inline-level cases are
  lost. In the 4,088 block-level cases, both main and this branch match 974;
  the prior block-level losses are gone, without changing the documented
  nested-float propagation boundary.
- The focused empty-line comparison is
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/auralis-watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/layout/1041-empty-inline-static-position`.
  Chromium gives `(0,0)` with no float, `(60,0)` for a float in the same block
  and for a direct sibling float band, and `(7,9)` for the explicit-inset
  control. Main differs on three of five answers; this change mends the two
  same-context float cases, leaving **1 difference, 0 LOST**: a float nested
  inside the preceding child block still gives Chromium `(60,0)` and main and
  the candidate `(0,0)`. The reason and scope boundary are below.
- `make -j2 asan-suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  the focused suite passed under AddressSanitizer and UndefinedBehaviorSanitizer.
- After the empty-IFC follow-up, `make -j2 test` passed **955/955 engine
  suites** plus **114/114** cross-origin checks; `make -j2 reference-diff`
  graded **35 pages, 308 boxes, 0 disagree** with Chromium 158; the 1041 suite
  passed under ASan/UBSan; and the existing Phase 774 block-flow suite passed.
- Broader task lanes run before this final, layout-only empty-IFC selector
  addition: conformance **1973/1973**; JS **1154/1158** (four existing failures,
  0 crashes/timeouts); DOM **678/678**; URL **1188/1188**; XML **1718/1718**;
  WPT **9570/9824** (254 listed failures, 0 unlisted). `make -j2 diff-trees`
  compared four 1,500-page sets with parse5 8.1.1, **0 corrected-tree
  differences**. `PYTHONPATH=/tmp/lxml-venv/lib/python3.11/site-packages make
  -j2 diff-xml` compared 4,000 documents with **0 DIFFER** and round-tripped
  **3000/3000** trees. `make -j2 fuzz` reported **0 findings**.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`,
  and `git diff --check` passed.

## Boundary: floats in a preceding nested block

The earlier `alone` probe was not empty with respect to the browser's float
context. An earlier child block has a left float whose exclusion continues into
the following positioned sibling; the sibling's inline static point is therefore
`x = 60`, even though it has no in-flow text. The focused comparison separates
this from the fixed cases: an empty line with a local/direct-sibling float is
now at `60`, but a float inside the preceding nested child block is still at
`0` in both main and the candidate while Chromium gives `60`.

In the engine, that float band belongs to the nested child's inline formatting
context and is not propagated out through its non-BFC parent to the following
sibling. The static-position marker can use a float band it receives; it cannot
supply this missing band. This is a pre-existing float-context propagation
gap, not a remaining error in the line-marker calculation, and general float
propagation is outside Task 873's inline-static-position scope. The original
edge probe therefore still reads the child as `(0,124.461,9.633,20)` versus
Chromium `(60,125,9.641,20)` (main was the same as the candidate). The `0.539`
vertical delta in that longer page is the existing line-height/font-metric
difference; the focused nested-float comparison isolates the horizontal `60px`
exclusion.

Phase 940's painting and line-splitting fixes were already present and were not
repeated here; the block-flow static-position path remains covered by Phase
774's suite. The remaining nested-float case is recorded as an explicit
boundary, not claimed as fixed by Phase 1041.
