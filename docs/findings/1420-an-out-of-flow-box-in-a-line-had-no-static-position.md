# An out-of-flow box in a line had no static position

Phase 1420, finding 1420. Found by the landing session's trial of #774 on
7 December 2026, `main` at `966c74d`, and recorded in
`docs/tasks/873-an-absolutely-positioned-box-among-text.md`; fixed by taking up
Auralis's #1041 on the person's word.

## The defect

An absolutely positioned box inside a line that states no inset of its own is
placed at its **static position** — where the flow would have put it (CSS 2.1
[§10.3.7](https://www.w3.org/TR/CSS21/visudet.html#abs-non-replaced-width),
[§10.6.4](https://www.w3.org/TR/CSS21/visudet.html#abs-non-replaced-height)).
The inline pass skipped the box before it could be measured, so nothing
recorded where it stood and it was placed at the corner of its containing
block instead: with a body margin of 8 and one line of text above, a
`<span style="position:absolute">` after the words of a paragraph read `0,0`
where Chromium 158 has it at the end of the words on its line.

The block-level half of the same fault went the other way. A positioned `div`
among text is not in the flow, so the flow never gives it a pen; it has no
static x of its own and takes the block-start edge — but with the inline pass
now recording pens, it took the *line's* pen for x, and a `text-align: center`
parent put it in the middle where Chromium puts it at the block's start.

## What mends it

`collect_items` keeps a zero-width marker for an out-of-flow child in the flat
item stream, in source order, and `break_lines` records the pen it stands at on
the pass that is placed. The pen is resolved after every line has its place, so
alignment, float intrusion, bidi and a dropped trailing collapsible space are
all in it. `ComputedStyle::out_of_flow_was_inline_level` says which half a box
is in, since blockification erases it, and `establishes_ifc()` counts an
inline-level out-of-flow child as inline content so a block whose only inline
child is a positioned span still gets the line — and the float bands — it would
have stood in. The x travels in the `LayoutBox::static_offset_x` slot (the
`inherited_bands_offset_y` union member, which an out-of-flow box never uses),
`-1` meaning "no line gave it a pen".

`rtl` takes the other half of §10.3.7: `right` is the static position there,
so a box in an `rtl` line is anchored by its **right** margin edge, and the
line's pen is read back from that end. Which side applies follows the strong
characters nearest the box (UAX #9 P2/P3), not the paragraph alone — the
browser reads Latin text beside a box from the line's left in a `dir="rtl"`
block and Hebrew from its right — and `LayoutBox::static_from_right` carries
that answer to the resolver.

Read back through `getBoundingClientRect` against Chromium 158, the four pages
of `tests/layout/1420-*-static-position` now agree line for line except one,
which is the float-propagation boundary and not this finding: an ordinary word
reads `0,0` there too, where Chromium reads `60,0`. The phase write-up says
which line, and why.

## What is still open

- An `rtl` line places its items in the logical order, so the distances a box
  takes from the right are logical too: with a padded inline between, the box
  reads `left=210` against the browser's `left=190`.
- An inline-level box in `writing-mode: vertical-*` is given a horizontal pen
  (`51,12` against `188,51`), the inline formatting context being horizontal.
- A float that overflows its block does not band the following sibling's line,
  so a static position beside it inherits that boundary.
