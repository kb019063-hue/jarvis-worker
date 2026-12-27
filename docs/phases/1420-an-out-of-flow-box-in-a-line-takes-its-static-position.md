# An out-of-flow box in a line takes its static position

**Phase 1420** finishes the third defect of `docs/tasks/873-an-absolutely-positioned-box-among-text.md`:
an absolutely positioned box among text kept no static position, so with no
inset of its own it was placed at the corner of its containing block instead
of where the line would have put it (CSS 2.1
[§10.3.7](https://www.w3.org/TR/CSS21/visudet.html#abs-non-replaced-width) and
[§10.6.4](https://www.w3.org/TR/CSS21/visudet.html#abs-non-replaced-height)).
Phase 940 had already mended the painting and the line splitting.

This is Auralis's work, taken up from its #1041 on the person's word: its
claim had been quiet since 19 December, sent back that day for an
AddressSanitizer heap-use-after-free, and no longer merged with `main` (998
commits behind, five files in conflict). What is taken is the static-position
part only. Its other scope — the overflow-aware `scrollHeight`/`scrollWidth`
walk, the flex-shrink reflow suite and the transform-origin mapping, where the
use-after-free and the conflict both were — is not in this phase; the task's
row does not name it. #1041 is closed and its name is in `tools/ci/retired.txt`.

## How the position is kept

An out-of-flow box is not part of the flow, and the inline pass dropped it
before it could be measured. Now `collect_items` keeps a **zero-width marker**
in the flat item stream where the box stands, in source order, and never makes
a fragment, a line item or a pixel of room of it. The glue rule looks past a
marker as it looks past a float, so `abcd <span style="position:absolute">X</span>efgh`
is still the one word `abcdefgh`.

`break_lines` consumes a marker on the pass that is placed and records the pen
it stands at. The pen is not the final answer: text alignment, float intrusion
and bidi move a line after it is broken, and `finish_line` drops a trailing
collapsible space the marker's pen still included. So each marker is held in a
`PendingStaticPosition` and resolved after every line has its place:

- an **inline-level** box takes the line's own origin plus the pen within it —
  `line.rect.x + inline_x` and `line.rect.y` — and a marker whose line was
  dropped a trailing space has the pen moved back by it;
- a **block-level** box takes the block-start edge for x, which
  `resolve_out_of_flow_positions` already answered (the right edge in `rtl` and
  in `vertical-rl`), and the start of its line for y, or that line's bottom
  when in-flow content precedes it;
- a box that ends up with no line at all — it is the only inline child, or the
  lines around it were empty — takes the sum of the finished line heights
  before it, not the estimate the float bands were asked with, so a taller
  line ended by `<br>` counts.

Two things had to say where the box stood before it could be skipped. The
computed style keeps `out_of_flow_was_inline_level`, set where blockification
erases it, because only an inline-level box takes the line's pen; a block-level
one keeps the block cursor's answer. And `establishes_ifc()` counts an
inline-level out-of-flow child as inline content: a block whose only inline
child is a positioned span still needs the line, and the float bands that line
would meet.

`static_offset_y` was already the static block position relative to the static
parent's content origin. Its x travels in the slot beside it — the
`inherited_bands_offset_y` union member — since an out-of-flow box never
inherits float bands and `LayoutBox` has a byte budget (392 of 400 used; a
separate field made it exactly 400 and failed the suites). `-1` in that slot
means "no line gave this box a pen", which is what a block-level or
non-line child records, so the block-start edge still answers for it.

## What it reads, against Chromium 158

Three pages of `tests/layout/` are compared line for line with the browser
(`tools/watch/chrome.sh --files`, the same driver a trial uses). Each line is a
position read back through `getBoundingClientRect`, relative to the box's
parent:

| page | lines | now differs from Chromium 158 |
| --- | ---: | ---: |
| `1420-inline-static-position` | 6 | 0 |
| `1420-block-level-static-position` | 7 | 0 |
| `1420-empty-inline-static-position` | 5 | 1 |
| `1420-rtl-static-position` | 15 | 0 |

Before this phase the same measures read the containing block's corner, as
Phase 774 recorded for the box with no offsets (`InlineBox #a [x=0 y=0 …]`,
where the line has it at 56, 8), and the block-level page was the other way
round: a block-level box took the line's pen where Chromium gives the
block-start edge.

The remaining line is `nested-float-context => 60,0` against this engine's
`0,0`, and it is not this phase's: a float that overflows its own block does
not band the next sibling block's line here, and an ordinary word in that place
reads `0,0` too where Chromium 158 reads `60,0` (`tt2 0,0` against `60,0` on a
page with no out-of-flow box in it at all). It is the float-propagation
boundary, not the static position.

`make -j2 test` passed all 1,224 engine suites and 114 cross-origin checks; the
suite `tests/suites/1420-an-out-of-flow-box-in-a-line-takes-its-static-position.cpp`
passes alone, and `tools/ci/check_docs.py` and `tools/ci/check_suites.py` are
clean.

## The side the pen is read from, and what a watch sent back

The first version read the pen in the line's logical item order and anchored
every box's **left** margin edge there. Virel's watch trialed it against
Chromium 158.0.0 on 25 December 2026 and found one case lost and two `rtl`
cases left: a `dir="rtl"` block whose only child is an out-of-flow box (no
line box at all) put it at `left=10` where the browser has `right=10`, and the
two `rtl` lines with an inline-block beside the box were wrong too.

CSS 2.1 §10.3.7 says `right` takes the static position in `rtl`, so the
right margin edge is anchored there and the pen is read back from the line's
right end (`line.rect.x + line.rect.width - inline_x`). Which side applies is
not the paragraph's direction alone, though: the browser reads
`abc <span abs> def` in a `dir="rtl"` block from the line's **left**
(`left=181.094`) and `אבג <span abs> דה` from its **right** (`left=149.828`),
and an atomic inline or an empty line from the paragraph's edge. That is UAX
#9 P2/P3 — the strong characters nearest the box decide — so
`strong_side()` reads them from the item stream and `LayoutBox::
static_from_right` carries the answer to `resolve_out_of_flow_positions`,
which anchors the right margin edge of such a box. The flags byte had room
(`sizeof(LayoutBox)` stays 392; suite 423's budget).

Measured with `tools/watch/chrome.sh --files` on `tests/layout/
1420-rtl-static-position` (15 lines): 0 differ, and the three earlier pages
are unchanged (0, 0 and the one float line below differ).

## What is still open

- A line laid out in `rtl` still places its items in the **logical** order;
  the side is now right, but the *distances* are logical. Where the line's
  items are not one text run the two disagree: a padded inline holding the
  box in a `dir="rtl"` block reads `left=210` here against the browser's
  `left=190` (the span's padding is counted on the wrong side of the pen).
  Reordering the items by bidi level is the work that would mend it.
- An inline-level out-of-flow box in `writing-mode: vertical-rl` or
  `vertical-lr` is given a horizontal pen: `rel=51,12` here against the
  browser's `188,51` (`vertical-rl`) and `12,51` (`vertical-lr`). The inline
  formatting context is horizontal throughout, so the pen of a vertical line
  is not measured at all; the block-level box in a vertical mode is placed
  from the block-start edge and holds.
- A float that overflows its block does not band the following sibling's line
  (above). The static position inherits that boundary.
