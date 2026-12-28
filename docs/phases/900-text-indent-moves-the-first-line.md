# Phase 900 — `text-indent` moves the first line

**Finding:** [`docs/findings/900-text-indent-was-read-and-never-laid.md`](../findings/900-text-indent-was-read-and-never-laid.md)

`text-indent` was a property of `getComputedStyle` and of nothing that laid a
line out. The cascade parsed it — it is on the known-property list, and the
read-back answered `44px`, `10%` and `calc(10% + 4px)` as written (the task's
table, [`docs/tasks/873-text-indent-moves-no-line.md`](../tasks/873-text-indent-moves-no-line.md),
measured all of that against `main` at `966c74d`) — but `ComputedStyle` had no
field for it, the parent copy never carried it, and
`LayoutBox::layout_inline_formatting_context` started every first line at
`current_x = 0.0f`. A block's first line began at the content edge whatever
the page declared, and a percentage, a `calc()` and a negative value were
equally invisible to layout.

## What changed

- `include/litebird/css/StyleResolver.hpp`: three members on `ComputedStyle`
  — `text_indent` (the used pixels), `text_indent_percent` and
  `text_indent_calc` (a share of the block's own inline-axis inner size and
  the length a `calc()` carried beside it, the way `width_percent` and
  `calc_parts.width` pair). The share is `kNoPercent` when there is none,
  and a negative share is a share: `text-indent: -10%` hangs the line out
  (Phase 892 brought that sentinel to the box lengths while this phase was
  in the sandbox; the fields ride it, and the `-5%` case is what both
  designs had to serve). The share is deliberately *not* in
  `has_percent_lengths()`: `resolve_percentages`' basis is the containing
  block's width, which is the wrong one — the share is resolved where the
  lines are broken (below).
- `src/css/StyleResolver.cpp`: `apply_longhand` takes `text-indent` — a
  length into `text_indent`, a bare percentage into the share, a `calc()`
  that kept one split by the existing `split_calc_percentage` (so
  `text-indent` joins `defers_its_percentage`), `initial`/`unset` back to 0,
  `inherit` keeping the copy of the parent's style. The parent copy in
  `resolve_style` and `ComputedStylePool::inherited_only` both carry the
  three members: an anonymous block that wraps a run of inline content
  establishes the formatting context the first line's indent is read from,
  so the copy that builds it has to carry the property. `hash()` includes
  the three members (the comment on `operator==` already says a member
  missing there costs a longer bucket and nothing else; `==` is `default` and
  compares them either way).
- `src/layout/LayoutBox.cpp`: in
  `layout_inline_formatting_context`, where step 1 has just settled the
  block's own content width, the first line starts at the indent instead of
  0: a length is used as stored, a share is `content.width * percent / 100
  + calc_static` (CSS Text 3, `text-indent`: *"Percentages: refers to block
  container's own inline-axis inner size"* — the landing session's
  reference run caught the first version resolving it against the
  *containing* block's width, where Chromium 158 lays `10%` of a 400px
  block in an 800px body as 40 and that version laid 80). An anonymous
  block takes the inherited indent only when it is its parent's first
  child (CSS 2.1 §16.1 — the same run caught a later sibling being
  indented again, where Chromium starts it at the edge); an element's own
  box is never anonymous and always takes it. The two
  `current_x = 0.0f` resets after a line ends keep the indent to the
  first line, and the wrap test `current_x + item.width > line_capacity`
  gives a negative indent's first line the room it lends.

## The suite

`tests/suites/900-text-indent-moves-the-first-line.cpp` lays out one page —
a body 800px wide (the viewport) holding blocks that are each 400px, so a
share of the wrong width is 80 where the answer is 40 — and reads the first
fragment of each line back against the box's content edge: a length (44, and
the second line of the wrapping block at 0 — the control that only the first
line moves), a percentage (10% of the block's own 400px is 40),
`calc(10% + 4px)` (44), `calc(40px + 4px)` (44), `-20px` (−20, hanging out),
`-5%` (−20 — a negative share of the same 400px), inheritance (a child
block carries its parent's 30 without declaring it), and mixed content: the
anonymous block around the first run inherits the 25 and the one after the
block child starts at 0 (CSS 2.1 §16.1, as Chromium lays it).

- `make suite SUITE=tests/suites/900-text-indent-moves-the-first-line.cpp`
  → `1 suite(s) passed`.
- The control: with `float current_x = s.text_indent` put back to `0.0f` and
  the suite rebuilt, the run ends on signal 6 at the first assertion
  (`near(line_offset(*length, 0), 44.0f)`) — the suite can fail, and it
  fails on the line the fix is.
- `make -j2 test` → **All 871 engine test suites passed**, cross-origin
  114 checks 0 failures.
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188 — the
  scores this phase's files can move, none of them moved.
- The landing session's reference run (Chromium 158, the same page blocks
  400px wide in a body 800px wide) measured 30 places: 22 wrong on `main`,
  18 of them right with this phase as first written, and the two above —
  the share's basis and the later anonymous block — mended from that run.

## Still open

- **Direction.** The indent is added to the line's starting x, which is the
  content edge this engine accumulates from; for an `rtl` container the
  start edge is the other one, and no suite here measures which way the
  indent hangs (the reference run saw the same: the indent does not move
  the right-hand start). A bidi line's first *visual* fragment is not what
  `fragments.front()` returns, so the reading the suite does is an LTR one.
- **Intrinsic sizes.** `min_content_width` / `max_content_width` (the
  fit-content path) do not know about the indent, so a shrink-to-fit box
  sizes its first line as if it started at the edge.
- The read-back is untouched: `getComputedStyle` still answers `10%` and
  `calc(10% + 4px)` as written, which is what it answered before this phase
  and what the task's table recorded.
