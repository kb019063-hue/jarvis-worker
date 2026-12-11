# Phase 1060: an out-of-flow box among text takes the inline cursor

Row 3 of the table (`docs/tasks/873-an-absolutely-positioned-box-among-text.md`)
named three defects in one place. Two of them are **already fixed on `main`** at
`10e357f`, and this phase begins by saying so, because the row's text still
reads as if all three are open:

- **an inline box among text is now painted.** `abcd <span style="position:
  absolute;left:100px;top:120px">X</span>efgh` draws `X` at 100, 120
  (`--dump-paint`), and its `getBoundingClientRect()` is `100 120`.
- **an out-of-flow block no longer splits its line.** `text <div style=
  "position:absolute">Z</div> more` draws `text` and `more` at the same `y`, one
  line.

What was left is the third: the **static position of an inline-level
out-of-flow box among text**. With no inset on the inline axis the box states no
offset, so CSS 2.1 §10.3.7 gives it its static position — where its hypothetical
inline box would start. The inline pass in `LayoutBox.cpp` skipped such a box
(`collect_items` returned at `is_out_of_flow()`), so no position was ever
recorded and the box was placed at the corner of its containing block:
`InlineBox #a [x=0 y=0 …]`, where the line had it at 44.08, 0.

## The change

`collect_items` no longer silently drops the box: it appends a placeholder item
of a new kind (`InlineItem::Type::OutOfFlow`) that carries the box and advances
nothing. The line-building loop, which is the only place that knows the cursor,
records `current_x + line_left` on the box when it reaches that item — the
intrusion of any float in scope is part of where the box would have been drawn —
and the line's top as its block-start offset when the block pass did not already
give one. `resolve_out_of_flow_positions` then places the box there instead of
at the containing block's corner, for the inline axis only: the block axis it
already had.

### The byte budget, and where the value lives

`sizeof(LayoutBox) < 400` (`tests/suites/423`) had **no byte free** — the class
was 392 and the next field cost 8 in alignment. Adding a `float` for the cursor
took it to 400 and the suite refused it, which is the guard doing its job.

The cursor is therefore stored in `inherited_bands_offset_y`, and that is sound
rather than a trick, because the two records are **provably disjoint**: the only
write to that field (`LayoutBox.cpp`, the block pass) is below the
`is_out_of_flow()` branch that `continue`s before it, and the only read is a box
reading its *own* offset while laying out its children, which an out-of-flow box
never does with this record. The cursor is stored negated, so a negative slot
means "an inline record" and a non-negative one is the band offset it always
was; `-0.0f` is caught by `std::signbit`, so a cursor of exactly 0 is still
distinguishable. Precision is untouched: `44.07` is answered as `44.07`.

A packed 16-bit-per-axis scheme and a side pointer were both tried first and
both rejected on this evidence: the packing lost the fraction (`44` for `44.08`)
and the pointer was 8 bytes, the same as the float.

## Verification

`tests/suites/1060-an-out-of-flow-box-among-text-takes-the-inline-cursor.cpp`,
five cases. Every expected pair is Chromium 158's, measured on the identical
markup through `tools/watch/chrome.sh` — including that the page is built by
script, because a `TestPage` that loads a whole page never lays it out.

| case | Chromium | this engine, before | this engine, now |
|---|---|---|---|
| `abcd <span abs>X</span>efgh` | `44.08 0` | `0 0` | `44.07 0` |
| the same with `left:50px` | `50 20` | `0 0` | `50 20` |
| `<span abs>X</span>xyz` (nothing before it) | `0 40` | `0 0` | `0 40` |
| after a `float:left;width:100px` | `143.25 60` | `0 0` | `143.24 60` |

The remaining hundredth is font-metric: this engine's serif advance for `abcd `
differs from Chromium's by 0.01px, which is why the same page's `abcd` and `efgh`
run positions differ by a hundredth too on `main`.

Also green: `make test` 972/972 and 114/114; `sizeof(LayoutBox)` still 392.

### What this does not fix, and one thing it found

A float's band can extend past the block that contains it, and this engine does
not carry it into the next block's line the way Chromium does: with a
`float:left;width:100px;height:60px` in a 40px-tall block, the *next* block's
line still avoids the float in Chromium (`140.94` for a box after `cccc `) and
does not here (`40.93`). That is float-avoidance across a block boundary, not a
static position, and it is left for its own row rather than pinned wrong here.

## Files

- `src/layout/LayoutBox.cpp`: `collect_items`' out-of-flow branch, the
  `OutOfFlow` item in the line builder, and the inline branch in
  `resolve_out_of_flow_positions`.
- `include/litebird/layout/LayoutBox.hpp`: `static_offset_x()` /
  `set_static_offset_x()` over the shared float, and why the sharing is sound.
- `tests/suites/1060-an-out-of-flow-box-among-text-takes-the-inline-cursor.cpp`.
