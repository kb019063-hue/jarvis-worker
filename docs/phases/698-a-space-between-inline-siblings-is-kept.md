# Phase 698 — a space between two inline elements of a block is kept

Task: row "A whitespace-only text node between two inline elements of a block is
dropped, so the space is lost (Phase 698, finding 698)" in the Open tasks table,
which sits under the inline-block row it is akin to. Finding 698.

`<p><b>Hello</b> <i>world</i></p>` painted "world" directly against "Hello". The
space between the two elements is a space of the line, and it was never laid out.

## What was wrong

Two rules in `src/layout/LayoutTree.cpp` removed the whitespace-only text node,
and both came in with commit `34826407` ("Implement Inline Formatting Context
(IFC 2.1)", 4 November 2026):

- `build_box()` turned an all-whitespace text node into a `" "` box only when its
  parent was inline (`parent_style->is_inline()`). Under a block parent such as
  `<p>` or `<div>` it returned `nullptr`, so the space never existed.
- `normalize_block_children()` skipped every all-whitespace text child of a block.
  Phase 264 (`5bbc3f0c`) added the `preserves_whitespace_text()` guard to that skip
  and to the one in `split_inline_box_around_blocks()`, for `white-space: pre`
  text; it did not change which spaces a block keeps.

A block's whitespace-only children are most often the newlines between block
children, which carry no space, so the skip was right for them and wrong for the
space between two inline children. The first rule only ever got it right for
inline parents, where the space survives anyway.

The claim this phase was opened with attributed the bug to Phase 683. That was
wrong: Phase 683 is about `text-decoration` runs in `PaintCommand.cpp` and does not
touch the layout tree. Git history for `LayoutTree.cpp` in this repository puts
the rule at `34826407`.

## What changed

- `build_box()` keeps the `" "` box under any styled parent. Whether it stays is
  decided later by the parent.
- A new `drop_collapsible_whitespace()` runs on each element's box, before the
  table and block normalisers. For a block container (`BlockNode`) or a table cell,
  a whitespace box stays only when inline content stands on both sides of it.
  Out-of-flow and floated siblings do not break the line, so they are looked past.
  A whitespace box next to a block-level box, or at the start or end of a line, is
  removed (CSS 2.1 §9.2.2.1, §16.6.1). Every other container (flex, grid, table,
  table rows, inline boxes) drops whitespace boxes as before.
- `normalize_block_children()` no longer skips whitespace. What survived
  `drop_collapsible_whitespace()` is an inline child of the block, and joins its
  anonymous inline group.

## Effect, measured with the layout probe

Paint positions before and after, at 40px serif:

| Markup | Before | After |
|---|---|---|
| `<p><b>Hello</b> <i>world</i></p>` | "world" x = 120.312 | 133.027 (one space, 12.7px) |
| `<div><span>KL</span> <span>MN</span></div>` | "MN" x = 56.4453 | 69.1602 |
| `<div><span>a</span>` newline `<span>b</span></div>` | "b" x = 23.8477 | 36.5625 |
| `<li>b <b>c</b> <i>d</i></li>` | "d" x = 62.6758 | 75.3906 |
| `<p><span>a</span> <span style="float:left">f</span> <span>b</span></p>` | "b" x = 45.8477 | 58.5625 |

Unchanged, and each is correct: whitespace at the start or end of a line; after a
`<br>`; between two blocks (`<div><p>a</p> <p>b</p></div>` puts `b` where it was);
before a block (`x <b>a</b>` newline `<p>y</p>`); between flex and grid items; and
between `<b>a</b><span> </span><i>b</i>`, where the space already sits in its own `<span>`.

## Verification

- `make -j2 all`: exit 0.
- `make -j2 suite SUITE=a_space_between_inline_siblings_of_a_block_is_kept`: passes.
  With the original `LayoutTree.cpp` it fails at line 37 (`gap > 8.0f`), so the
  suite holds the fix.
- `make -j2 test`: exit 0.
- `make -j2 wpt`: 9570/9824 subtests pass, the same count as before.
- `make -j2 render-conformance`: exit 0. Reftests 73/75 with the two recorded
  failures, 41/41, canvas 45016/45016.
- `python3 tools/ci/check_suites.py`: the suite is in the form of its README.

## Still open

- `white-space: pre-line` and `pre-wrap` text is governed by the existing
  `preserves_whitespace_text()` guard, which this phase does not change. It was not
  measured separately.
- The spacing between two inline-blocks is measured only in the probe above (one
  space, as CSS puts it); no reftest covers it yet.

## Files

`src/layout/LayoutTree.cpp`, `tests/suites/698-a-space-between-inline-siblings-is-kept.cpp`,
`docs/tasks/698-a-whitespace-only-text-node-between-inline-siblings-is-dropped.md`,
`docs/findings/698-the-space-was-dropped-by-the-block-that-held-it.md`, `AGENTS.md`
