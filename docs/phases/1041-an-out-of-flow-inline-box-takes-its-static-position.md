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

**The inline collector retains zero-width markers for both outside levels.**
`InlineItem::OutOfFlow` keeps an originally inline-level box at its source-order
position without creating a fragment, taking space, changing line metrics, or
entering paint. After text alignment, float intrusion and bidi placement settle
the line, it takes the final line origin plus its pen. A marker on an empty
line uses the completed line heights before it. A trailing collapsible space
trimmed at line finish is removed from the inline marker's pen too.

A distinct `BlockOutOfFlow` marker records a block-level box in an inline
formatting context without giving it an inline x coordinate. Its static x is the
block-start edge; its static y is the line start when no in-flow inline content
precedes it and the line end when content does. The marker has zero width and
does not split the actual inline run. In a block formatting context, the box
remains a sibling and `layout_block` records its block-flow cursor as before.
Whitespace collapsing looks past both kinds of marker, so neither duplicates
nor erases a collapsed space.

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

**Anonymous inline runs preserve each marker's outside level.** When
block-child normalization wraps inline siblings in an anonymous block, an
adjacent inline-level out-of-flow box stays inside that run (including before a
run after a block) and uses the line's aligned pen. A block-level out-of-flow
box stays a sibling and does not reset the current anonymous run, so the in-flow
content on both sides still lays out as one line. If the parent itself remains
an IFC, its distinct block marker records the hypothetical block point without
inheriting `text-align`, `text-indent` or float intrusion. If normalization has
made the parent use block flow, `layout_block` supplies the cursor after the
preceding anonymous run. The full Lander comparison confirmed that keeping this
block path separate removes the block-level alignment/indent/float losses while
preserving the line-position fixes for inline-level boxes.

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
- With the current `origin/main` baseline `dfa8f4d92` in
  `$WATCH_STATE/pm/litebird`, run
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/auralis-watch/current-inline TRY_LOT=build/litebird bash tools/watch/try.sh tests/layout/1041-inline-static-position`.
  Chromium 158 and the candidate answer all six position questions alike;
  main differs on five, the candidate mends five, and **0 are LOST**. The five
  mended points are the centered/moved-parent inline (`155,0` relative to its
  line), a nested inline (`125,0`), a wrapped line after trimmed space (`48,0`),
  a float-intruded line (`99,0`), and an RTL line (`271,0`). The explicit-inset
  control stays `7,9` on main and with the change.
- The block-level page,
  `tests/layout/1041-block-level-static-position`, compares seven positions:
  main differs on two and the candidate mends both, **LOST 0**. The controls
  keep a block-level box at the block-start despite centering, indent, or a
  float; after inline content it is at the line end (`0,20`); an `inline-flex`
  box uses the centered line position (`80,0`); explicit insets stay `7,9`.
- The full Lander-generated `oof` page (7,604 cases, 30,417 output lines),
  compared with Chromium 158 and `main` `dfa8f4d92`, reports **2,258 mended,
  LOST 0** (main differs on 13,724 lines; this branch differs on 11,466). Of
  these, 1,452 are inline-level and 806 are block-level. Among 3,516
  inline/inline-block/inline-flex cases, main matches 712 and this branch 2,164;
  in 4,088 block-level cases, main matches 974 and this branch 1,780. No cases
  are lost, and the documented nested-float propagation boundary remains.
- The focused empty-line comparison is
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/auralis-watch/current-empty TRY_LOT=build/litebird bash tools/watch/try.sh tests/layout/1041-empty-inline-static-position`.
  Chromium gives `(0,0)` with no float, `(60,0)` for a float in the same block
  and for a direct sibling float band, and `(7,9)` for the explicit-inset
  control. Main differs on three of five answers; this change mends the two
  same-context float cases, leaving **1 difference, 0 LOST**: a float nested
  inside the preceding child block still gives Chromium `(60,0)` and main and
  the candidate `(0,0)`. The reason and scope boundary are below.
- On the merged candidate, `make -j2 test` passed **969/969 engine suites**
  plus **114/114** cross-origin checks. The 1041 suite also passed under
  AddressSanitizer and UndefinedBehaviorSanitizer; the existing Phase 774
  block-flow suite passed.
- `python3 tools/ci/check_suites.py`,
  `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check`
  passed. Earlier broader task lanes (before the final block-level marker) were:
  conformance **1973/1973**; JS **1154/1158** (four listed failures, 0
  crashes/timeouts); DOM **678/678**; URL **1188/1188**; XML **1718/1718**;
  WPT **9570/9824** (254 listed failures, 0 unlisted); `make -j2 diff-trees`
  compared four 1,500-page sets with parse5 8.1.1 with **0 corrected-tree
  differences**; `make -j2 diff-xml` compared 4,000 documents with **0 DIFFER**
  and round-tripped **3000/3000** trees; `make -j2 fuzz` reported **0 findings**.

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
