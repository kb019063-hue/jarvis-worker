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

**An IFC applies min/max-height constraints even when it creates no line.**
`layout_block` used to return from its IFC path before the ordinary block-height
clamps. Apply the max-height and then min-height clamps before that return,
including the border-box padding adjustment; min-height therefore wins when it
exceeds max-height, as it does in the ordinary block path too. This preserves
the height of a positioned wrapper whose only inline child is the zero-width
marker, and repairs the existing empty-inline IFC case as well; it does not
synthesize a line or change the marker's static position. The regression case
uses `min-height:15px; max-height:10px`: the wrapper stays 15px high and its
following block starts at y=25. A second control exercises the ordinary block
path's same min-over-max rule.

**A positioned box's float computes to none.** The style resolver now clears
`float` for absolute and fixed boxes after the cascade, as CSS 2.1 §9.7
requires. A `float:left` or `float:right` on an out-of-flow inline-level child
therefore cannot send the child through float placement or consume line width;
the original inline-level marker stays in the source-order run. The box still
uses the line/block static point when the relevant inset is `auto`.

**Scrollable overflow starts at the scroll origin and keeps layout and paint bounds distinct.** The candidate extends Task 873's remediation to `scrollHeight` and `scrollWidth`, which previously returned only the used padding-box dimensions after `height` or `max-height` cut the content. Once positions settle, `LayoutTree` performs an iterative post-order walk over layout boxes, line boxes and inline fragments, then stores each element's overflow dimensions only when they exceed its padding box. The padding box is the initial scroll area: overflow beyond the LTR left edge, RTL right edge, or top edge is unreachable and cannot enlarge the corresponding metric; overflow on the far side remains measurable. A rectangle wholly past an origin on either axis does not create overflow on the other axis. The far-edge padding is retained when reachable content extends the area.

For transformed descendants, the walk maps the border and scroll-area bounds through the transform. A scroll container retains both the descendant's layout bounds and its transformed bounds; an overflow-visible ancestor propagates the transformed bounds without letting an inaccessible negative edge enlarge its scroll size. Visible in-flow descendant overflow propagates. A non-visible overflow box retains its own scrollable area but clips it from ancestors, and out-of-flow children do not enlarge an ancestor's area; their saved static-position geometry is unchanged. Empty `<br>`-only lines contribute to a non-visible scroll container, but an overflow-visible box ignores empty lines after the last non-empty line. Thus leading empty lines before later content still affect the later line's position, while trailing empty lines do not extend the visible box's scroll area. The getters return the stored extent with the padding-box size as the floor. This keeps a clipped inline panel's full line height available to the script that opens it, without letting fixed-position descendants create page overflow.

## Verification

- `make -j2 suite SUITE=tests/suites/1041-out-of-flow-inline-static-position.cpp`:
  one suite passed. It checks a centered line in a parent moved after layout,
  explicit `left`/`top`, a nested inline parent, a marker before a wrapped word
  after a collapsed space, a tall line ended by `<br>`, a float-wrapped
  anonymous run, an out-of-flow inline child alone on a float-intruded empty
  line, block-level boxes with alignment/indent/words/floats, an `inline-flex`
  control, and DOM geometry. It also covers an IFC with
  `min-height:15px;max-height:10px` (15px height; following block at y=25), the
  ordinary block path's min-over-max rule, min-height with no fragments, the
  empty-inline and border-box controls, a positioned box whose declared float
  must neither relocate it nor consume line width, and CSSOM scroll metrics for
  clipped inline/block content, fixed/two-line heights, padding/borders,
  unreachable negative offsets in LTR/RTL, positive overflow, transformed
  descendants, empty/leading/trailing `<br>` lines, clip propagation and panel
  expansion.
- `make -j2 suite SUITE=tests/suites/774-absolutely-positioned-boxes-with-no-offsets-take-their-static-position.cpp`:
  the existing block-flow static-position suite passed.
- `make -j2 all`: build complete. `sizeof(LayoutBox)` is 392 bytes.
- With current `origin/main` baseline `c28f7f49` in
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
  compared with Chromium 158 and `main` `c28f7f49`, reports **2,258 mended,
  LOST 0** (main differs on 13,724 lines; this branch differs on 11,466). Of
  these, 1,452 are inline-level and 806 are block-level. Among 3,516
  inline/inline-block/inline-flex cases, main matches 712 and this branch 2,164;
  in 4,088 block-level cases, main matches 974 and this branch 1,780. No cases
  are lost, and the documented nested-float propagation boundary remains.
- Re-running the generators Lander supplied in comment #7625864937 against
  Chromium 158, `main` `c28f7f49`, and the isolated candidate with the corrected
  min/max ordering: `mh` (2,731 lines) differs on 560 lines on main and **0**
  with the fix; **560 mended, LOST 0**. This includes the min-height/max-height
  conflicts, all at 15px with the following block at y=25. `oof2` (15,306
  lines) differs on 5,936 lines on main and 3,861 with the fix; **2,075 mended,
  LOST 0**. The remaining `oof2` differences include pre-existing main
  mismatches; this records local line comparisons, not Lander's acceptance of
  the head.
- The overflow-aware continuation was compared with Chromium 158 and `main`
  `96dec67` after the new pages became loss-free: `acc` (2,017 lines) changed
  from 970 main differences to 103 candidate differences (**867 mended, LOST
  0**); `mh3` (1,025 lines) changed from 312 to 243 (**69 mended, LOST 0**).
  The required regressions also hold on this baseline: `mh` 560/0, `oof2`
  2,085/0 and `oof` 2,258/0 mended/lost. These are local comparisons, not
  Lander acceptance.
- The focused empty-line comparison is
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/auralis-watch/current-empty TRY_LOT=build/litebird bash tools/watch/try.sh tests/layout/1041-empty-inline-static-position`.
  Chromium gives `(0,0)` with no float, `(60,0)` for a float in the same block
  and for a direct sibling float band, and `(7,9)` for the explicit-inset
  control. Main differs on three of five answers; this change mends the two
  same-context float cases, leaving **1 difference, 0 LOST**: a float nested
  inside the preceding child block still gives Chromium `(60,0)` and main and
  the candidate `(0,0)`. The reason and scope boundary are below.
- On the isolated candidate of current `main` plus this fix, `make -j2 test`
  passed **980/980 engine suites** plus **114/114** cross-origin checks. The
  focused 1041 suite and the existing Phase 774 block-flow suite passed; both
  focused suites passed under AddressSanitizer and UndefinedBehaviorSanitizer.
  The current local checkout passed **969/969** engine suites and **114/114**
  cross-origin checks with the overflow-aware implementation.
- `python3 tools/ci/check_suites.py`,
  `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check`
  passed. Earlier broader task lanes (before the final block-level marker) were:
  conformance **1973/1973**; JS **1154/1158** (four listed failures, 0
  crashes/timeouts); DOM **678/678**; URL **1188/1188**; XML **1718/1718**;
  WPT **9570/9824** (254 listed failures, 0 unlisted); `make -j2 diff-trees`
  compared four 1,500-page sets with parse5 8.1.1 with **0 corrected-tree
  differences**; `make -j2 diff-xml` compared 4,000 documents with **0 DIFFER**
  and round-tripped **3000/3000** trees; `make -j2 fuzz` reported **0 findings**.
- On the current overflow-aware worktree, `make -j2 render-conformance` reports
  77/78 pages matching (one recorded difference), 41/41 body-origin pages, and
  45,016/45,016 Canvas-to-data-URL checks. `make -j2 reftests` passes its six
  controls and grades 502 pairs: 362 agree, 140 are already recorded in the
  ledger, and none are ungraded.
- The full `make deep` was not run: its repository memory gate rejects this
  3.8-GB sandbox. The bounded layout/paint subset
  `python3 tools/fuzz/deep_pages.py --binary build/litebird --depth 512 --only div --jobs 1 --timeout 90 --memory-mb 1000 --output-mb 128 --quiet`
  completed **9 runs over 3 pages, 0 failed**.

### Latest flex and reachable-overflow retest

This supersedes the earlier local comparison table above, which was on an
older main and still had flex losses. The current candidate was tested in an
isolated trial worktree made from `origin/main` `311889ee`, PR head
`b18bcbc9`, and the flex/reflow and reachable-overflow changes in this phase. The reference
was Chromium 158; the pages ran through `tools/watch/try.sh`, with the clean
main and trial binaries. Every process exited 0.

| page | readings | main differs | candidate differs | mended | LOST |
| :--- | ---: | ---: | ---: | ---: | ---: |
| Junco `scroll2` | 1,297 | 223 | 103 | 120 | 0 |
| Lander `sc` | 3,673 | 791 | 435 | 356 | 0 |
| Lander `oof` | 30,417 | 13,424 | 10,918 | 2,506 | 0 |
| Lander `oof2` | 15,306 | 5,832 | 3,846 | 1,986 | 0 |
| Lander `mh` | 2,731 | 100 | 0 | 100 | 0 |
| Lander `acc` | 2,017 | 684 | 103 | 581 | 0 |
| Lander `mh3` | 1,025 | 294 | 233 | 61 | 0 |
| Junco `near2` | 2,305 | 1,088 | 960 | 128 | 0 |
| focused inline static-position page | 6 | 5 | 0 | 5 | 0 |
| focused block static-position page | 7 | 2 | 0 | 2 | 0 |
| focused empty-inline page | 5 | 3 | 1 | 2 | 0 |
| flex-overflow controls | 60 | 14 | 0 | 14 | 0 |
| flex-table shrink controls | 31 | 11 | 0 | 11 | 0 |

The `scroll2` send-back is now loss-free: 120 of the 223 main mismatches are
mended, and none of the browser-correct answers on main are lost. On `sc`,
all 93 losses from the returned head are cleared, including its 83 negative-
side overflow readings, both empty-line cases, and all eight readings that
exposed flex sizing. The
column algorithm now distributes negative free space using each item's
`flex-shrink × flex base size`, freezes at the minimum, and reflows affected
items at their allocated height. Row flex items are reflowed at their final
width, so the shrunk table's row and cell no longer retain the hypothetical
150px widths. The 60-line and 31-line controls both report **LOST 0**.

`tests/suites/1041-flex-shrink-reflows-items.cpp` passes in the focused run and
in the full suite. It checks column shrink, fixed margins, a direct percentage-
height child (which must be reflowed), and both row/column table allocation.
The selective reflow predicate does not walk or mark an ordinary block's
subtree for a height-only allocation unless that block has a direct percentage
height/inset dependency; flex, grid and table items still relayout their own
formatting contexts. Unchanged main-axis sizes return without relayout.

On this trial tree, `make -j2 all` completed and `make -j2 test` passed
**1,067/1,067 engine suites** plus **114/114 cross-origin checks**. The
focused flex suite passed. The static-position pages above retain their earlier
mends, and the full `oof` page has no LOST lines. These are local comparisons,
not a landing-session verdict or hold line.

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

### Final landing-page follow-up on the isolated trial

The remaining font and line-box neighbors were rerun against Chromium 158,
`origin/main` `311889ee`, and the candidate with the overflow-aware metrics,
flex reflow, and static-position fixes. Every process exited successfully and
reached its end marker:

| page | readings | main differs | candidate differs | mended | LOST |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `txt` | 1,290 | 649 | 649 | 0 | 0 |
| `font` | 1,021 | 192 | 192 | 0 | 0 |
| `lh` | 2,794 | 1,423 | 1,423 | 0 | 0 |
| `cid` | 4,936 | 2,875 | 2,875 | 0 | 0 |

These are line-comparison counts, not a claim of byte-for-byte identity. The
`pic` page was compared pixel by pixel in Chromium 158 across its 70 cells:
13 agree with the browser on both builds, 40 are mended, **LOST 0**, 8 are
nearer, 9 are as far, and none are farther.

Fresh repository checks on this isolated candidate also passed: `diff-xml`
compared 4,000 documents with 0 disagreements and round-tripped 3,000/3,000
trees; `reference-diff` matched all 308 boxes on 35 pages; `diff-computed`
graded 2,646 answers across 200 cases with 0 disagreements. Plain-build
fuzzing completed 400 parser mutations, 400 pipeline runs, 600 XML mutations,
2,400 media cases, 5,009 color inputs, 2,000 Brotli mutations, and 57 curated
plus 150 mutated network cases, all with 0 findings. The `make fuzz` wrapper
itself requires the absent sanitizer binary in this sandbox; these smoke runs
used the normal build, and no ASan or deep run was attempted, per the repository
memory guidance.
