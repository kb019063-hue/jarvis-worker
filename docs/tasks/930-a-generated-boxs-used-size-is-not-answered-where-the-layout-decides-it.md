# A generated box's used size is not answered for a flex item that grows, a vertical writing mode or a legacy display keyword

**Still open:** `getComputedStyle(el, "::before").width` and `.height` answer
the used size of a box that is laid out since Phase 930, as Chromium 158
does, except where the size is the layout's to decide and the computed reader
cannot reach it. Measured on 8 December 2026, on pages in a block 300px wide
with `font: 10px/12px monospace`, the engine against Chromium 158.0.8127.0:

- **A flex item that grows.** `#a7::before { content: "x"; flex-grow: 1 }` in
  `<div style="display:flex">t</div>`: Chromium `293.969px` by `12px`, the
  engine `auto` by `auto`; with `width: 100px; flex-grow: 1`, Chromium
  `293.969px` and the engine `100px` by `auto`. The free space is the other
  items' to give — the text run beside the box, and every other item's base
  size — and only the flex layout has it. The originating element reads the
  same way: an `<i>` with `flex: 1` in a `display: flex` container is `auto`
  by `auto` in the engine and `300px` by `12px` in Chromium.
- **A vertical writing mode.** `display: block; writing-mode: vertical-rl`:
  Chromium `12px` by `6.03125px`, the engine `auto` by `auto`. There `width`
  is the block axis and `height` the inline axis, which the reader does not
  work out.
- **A `display` the engine does not know.** `display: -webkit-box`,
  `-webkit-flex`, `-webkit-inline-box`, `-webkit-inline-flex` and `ruby-text`
  compute to `inline` in the engine, on an element as on a box, so the box has
  no size: Chromium answers `300px` by `12px` for the first two and
  `6.03125px` by `12px` for the next two, and keeps the keyword in `display`
  (or reads `flex` and `inline-flex`).
- **An empty box that stretches** in a flex container whose height is not
  given: `content: ""` beside the text `t` is `0px` by `12px` in Chromium, the
  height of the line it shares, and `0px` by `0px` in the engine.
- **A grid item in a row the container's height does not fix.**
  `justify-self: start` in `<div style="display:grid;height:40px">t</div>`:
  Chromium `6.03125px` by `20px`, the engine `6.02051px` by `40px`, which is
  the container's height and not the row's.
- **Lengths the cascade does not know.** `lh`, `cap` and `ic` are not units to
  the engine's cascade, so `width: 10lh` is dropped and the box is as wide as
  its containing block, `300px` where Chromium gives `120px`, on an element as
  on a box; `ch` and `ex` are half the font size there, so `10ch` is `50px`
  where Chromium gives `60.2031px`.
- **Where the engine's own layout of the originating element differs from a
  browser's, the box's containing block does too.** The engine's user-agent
  sheet gives no margin or padding to `li`, `blockquote`, `figure`,
  `fieldset`, `legend`, `hr`, `progress`, `meter`, `button` or the table
  parts: the box of a `li` is `300px` wide where Chromium gives `260px`, of a
  `blockquote` `300px` where `220px`, of a `progress` `300px` where `100px`.
  And the `input` types Chromium lays out with content — `file`, `range`,
  `color`, `date`, `time`, `datetime-local`, `month`, `week` — generate no box
  in the engine (`auto` by `auto`, where Chromium gives the control's size,
  `289px` by `15px` for a file input).
- **The other used lengths of a laid-out box, which the element itself does
  not answer either.** The landing session's second page (8 December,
  19:56 UTC, wrong on `main` too) found `min-height` reading `auto` where
  Chromium gives `0px`. A probe of twenty boxes and eight elements on this
  head (20:01 UTC, and again on the merge of `main` `85011f7c` at 20:35 UTC)
  agrees, and adds what that page showed: ~~`min-width: auto` reads `auto`
  where `0px`~~; `margin: 0 auto` on a block box reads `auto` on
  both sides where Chromium gives `100px`, and `margin-left: auto` beside
  `margin-right: 20px` reads `auto` where `180px`; the `top`, `left`, `right`
  and `bottom` of an absolutely positioned box read `auto`, or the percentage
  as written, where Chromium gives the used offset; and the `right` and
  `bottom` of a relatively positioned one read `auto` where Chromium gives
  `-10px` and `-5px` for `left: 10px; top: 5px`. The percentages of `margin`
  and `padding` are the used values on a box since this phase, and are still
  as written on an element. An `auto` margin follows from the containing block
  and the used size the reader has; an `auto` inset is the box's static
  position, which only the layout has.

**The min sizes are mended in Phase 1504**
([phase](../phases/1504-the-min-sizes-compute-auto-to-zero-unless-an-item.md),
[finding](../findings/1504-the-initial-auto-was-answered-of-every-box.md)):
`min-width` and `min-height` answer `0px` for the initial `auto` on every box
that is no flex or grid item, and keep `auto` on an item of one, a generated
box taking the answer of the box its originating element made -- 22 of the 24
readings the phase took differed on `main` and none differ now. What it left,
the **logical** pair, is mended too: see below.

**The logical size bounds are mended in Phase 1547**
([phase](../phases/1547-the-min-and-max-sizes-are-one-family-in-both-spellings.md),
[finding](../findings/1547-a-size-bound-answered-only-its-own-spelling.md)):
`min-inline-size`/`min-block-size` and `max-inline-size`/`max-block-size` are
the same values as their physical partners, by the writing mode's axes -- the
declaration applied last answers both spellings, a logical name nobody declared
answers the initial value its partner holds (`0px`, `auto` on a flex or grid
item, `none` for a `max`), and the same table turns the pair round in a
vertical mode. 33 readings agree with Chromium 158. What that phase leaves, and
this row still holds, is the **used** size: `inline-size`/`block-size` answer
the layout's length in Chromium and `auto` here, as do a box's used
`width`/`height` under a `min-height` and a vertical mode's used sizes.

**The logical size names are mended in Phase 1584**
([phase](../phases/1584-a-logical-size-declaration-sizes-the-box.md),
[finding](../findings/1584-a-logical-size-never-reached-the-box.md)): the six
logical size declarations now size the box (`inline-size: 50px` is 50 wide,
`max-inline-size: 40px` clamps, `min-block-size: 40px` holds an empty box open)
and `getComputedStyle(el).inlineSize`/`blockSize` answer the used length on the
axis the writing mode gives them, either declaration order. What that leaves,
and this row still holds, is the **vertical writing mode's layout**: the axis a
logical size names is right and the other one is the block's own, because the
engine lays every block out horizontally.

## Files

`src/js/DomStyleBindings.cpp` (`generated_used_size`, `generated_containing_block`,
`box_level`, `blockified_display`, the `display` branch of `computed_longhand`),
`src/css/StyleResolver.cpp` (`default_user_agent_stylesheet`, the length units
of the cascade), `src/layout/` (the flex and grid layout the sizes come from),
`tests/suites/`

## Described in

CSSOM 1 §7 (the resolved values of `width` and `height`); CSS 2.1 §10.3 and
§10.6; CSS Display 3 §2.7 (blockification); CSS Sizing 3 §2.1; CSS Box
Alignment 3 §5.3; CSS Pseudo-Elements 4 §4.1; HTML §4.11.1;
`docs/phases/930-getcomputedstyle-answers-for-before-and-after.md`, §4

## Note

The reader answers from the box's own computed style and the containing block
the originating element's layout box gives, and says so when it cannot: what
is left is what only the layout knows. Start from the layout's own answer.
The engine lays a generated box out as an inline run (`LayoutTree.cpp`,
`generated_run`), so ask for the box's size there — the flex algorithm's final
main size, the grid area's size, the line's cross size — and keep what the
reader works out for the boxes no layout box is kept for. Two of the seven are
not the box's own: a `display` keyword the cascade does not map, and a length
unit it does not know, are wrong on every element first. The rest follows the
engine's user-agent sheet, which is its own row.
