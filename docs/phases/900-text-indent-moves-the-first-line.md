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

- `include/litebird/css/StyleResolver.hpp`: four members on `ComputedStyle`
  — `text_indent` (the used pixels), `text_indent_percent` and
  `text_indent_calc` (a share of the containing block's width and the length
  a `calc()` carried beside it, the way `width_percent` and
  `calc_parts.width` pair), and `text_indent_has_percent`. The share has its
  own flag instead of the `-1` sentinel the box lengths use because
  `text-indent: -10%` is a share that hangs the line out, not "none" — the
  shape of the open negative-percentage row (row 6) that this property was
  not going to inherit. `CalcParts` gains `text_indent`, and
  `has_percent_lengths()` counts the new flag so `resolve_percentages` runs
  for a box whose only percentage is its indent.
- `src/css/StyleResolver.cpp`: `apply_longhand` takes `text-indent` — a
  length into `text_indent`, a bare percentage into the share, a `calc()`
  that kept one split by the existing `split_calc_percentage` (so
  `text-indent` joins `defers_its_percentage`), `initial`/`unset` back to 0,
  `inherit` keeping the copy of the parent's style. The parent copy in
  `resolve_style` and `ComputedStylePool::inherited_only` both carry the
  four members: an anonymous block that wraps a run of inline content
  establishes the formatting context the first line's indent is read from,
  so the copy that builds it has to carry the property. `hash()` includes
  the four members (the comment on `operator==` already says a member
  missing there costs a longer bucket and nothing else; `==` is `default` and
  compares them either way).
- `src/layout/LayoutBox.cpp`: `resolve_percentages` recomputes
  `text_indent` from the share each time it runs (idempotent, like every
  other percentage: `basis * percent / 100 + calc_static`, and the flag — not
  the sign — decides whether there is a share at all), against the same
  `width_basis` a margin takes. In the inline formatting context the first
  line starts at `s.text_indent` instead of 0; the two `current_x = 0.0f`
  resets after a line ends are what keep the indent to the first line, and
  the wrap test `current_x + item.width > line_capacity` gives a negative
  indent's first line the room it lends.

## The suite

`tests/suites/900-text-indent-moves-the-first-line.cpp` lays out one page of
seven blocks at a 400px viewport and reads the first fragment of each line
back against the box's content edge: a length (44, and the second line of the
wrapping block at 0 — the control that only the first line moves), a
percentage (10% of the 400px containing block is 40), `calc(10% + 4px)` (44),
`calc(40px + 4px)` (44), `-20px` (−20, hanging out), `-5%` (−20, the share
that the `-1` sentinel would have dropped), inheritance (a child block
carries its parent's 30 without declaring it), and mixed content (the
anonymous block around the first run of inline text inherits the 25).

- `make suite SUITE=tests/suites/900-text-indent-moves-the-first-line.cpp`
  → `1 suite(s) passed`.
- The control: with `float current_x = s.text_indent` put back to `0.0f` and
  the suite rebuilt, the run ends on signal 6 at the first assertion
  (`near(line_offset(*length, 0), 44.0f)`, line 64) — the suite can fail,
  and it fails on the line the fix is.
- `make -j2 test` → **All 868 engine test suites passed**, cross-origin
  114 checks 0 failures.
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make url-conformance` 1188/1188 — the
  scores this phase's files can move, none of them moved.

## Still open

- **Direction.** The indent is added to the line's starting x, which is the
  content edge this engine accumulates from; for an `rtl` container the
  start edge is the other one, and no suite here measures which way the
  indent hangs. A bidi line's first *visual* fragment is not what
  `fragments.front()` returns, so the reading the suite does is an LTR one.
- **Intrinsic sizes.** `min_content_width` / `max_content_width` (the
  fit-content path) do not know about the indent, so a shrink-to-fit box
  sizes its first line as if it started at the edge.
- **Where the IFC runs.** The change applies wherever
  `layout_inline_formatting_context` runs — an inline-block or a table cell
  with inherited `text-indent` indents its own first line the same way. That
  is the block-container rule read straight, and it was not measured against
  Chrome or Firefox before it was written.
- The read-back is untouched: `getComputedStyle` still answers `10%` and
  `calc(10% + 4px)` as written, which is what it answered before this phase
  and what the task's table recorded.
