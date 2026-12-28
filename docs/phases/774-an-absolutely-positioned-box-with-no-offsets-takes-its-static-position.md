# An absolutely positioned box with no offsets takes its static position

**Phase 774, finding 774.** CSS 2.1 §10.6.4, the vertical half of absolute
positioning, and §10.3.7, its horizontal half, agree on what a box that states
no offset does: it stays where the flow would have put it. That place has a
name, the **static position**, and it is a number the layout has already
computed and then thrown away. This engine placed every such box at the corner
of its containing block instead, whatever the flow had put before it.

```html
<body style="margin:8px"><p>Some text here</p>
<div id="c" style="position:absolute;width:50px;height:50px"></div></body>
```

`--dump-layout` put `#c` at `[x=0 y=0]`, the origin of the initial containing
block, while the paragraph it follows sits at `y=8`. Its children were shifted
by the same amount, so every page with an absolutely positioned box that follows
other content was drawn in the wrong place.

## Why the corpus did not catch it

`tests/reference/corpus/abspos-static.html` is named for this behaviour and
passes either way. Its `#a` is the **first** child of `#w`, so the point where
the flow left the cursor and the origin of `#w`'s padding box are the same
point, and a box placed at one is placed at the other. `#b` and `#c` state
offsets, so they never asked the question. A page can pin a rule and miss the
defect by arranging its boxes where the two answers coincide.

## The fix

Two edits, in the two places that between them know the answer.

**`layout_block` records the cursor before it drops the box.** Its child loop
skips out-of-flow children with a bare `continue`, which is correct for laying
out the flow and fatal for placing the box: the loop is the only place that
knows where the cursor is while the box is still among its siblings.

```cpp
if (cs.is_out_of_flow()) {
    child->static_offset_y = y_cursor + pending_margin.value();
    continue; // Handled in out-of-flow pass
}
```

`y_cursor` is the border-box bottom of the last in-flow sibling and
`pending_margin` the strut that sibling's bottom margin is still pending in, so
their sum is the top of the next box's *margin* box — which is exactly the edge
§10.6.4 names. Out-of-flow margins collapse with nothing (§8.3.1), so there is
no `MarginStrut::append` here and no `at_parent_top` test: the two margins add.

**`resolve_out_of_flow_positions` reads it back**, on both axes, only where the
box states no offset:

```cpp
} else if (at_static) {
    y = static_parent->dimensions.content.y + box->static_offset_y +
        d.margin.top + d.border.top + d.padding.top;
}
...
else if (at_static) x = static_parent->dimensions.content.x + margin_left +
                        d.border.left + d.padding.left;
```

`at_static` is `static_parent && box->static_offset_y >= 0.0f`. A box whose
parent never ran `layout_block` over it — a flex or grid container, an inline
formatting context — keeps `-1` and keeps the old behaviour, so this change
reaches only the boxes it has a measured answer for.

## Three things the reference engine settled

Each of these was a guess until Chromium was asked, and each guess was wrong.

**The record is relative, not absolute.** A box inside an absolutely positioned
box is placed by the same pass that lays that box's children out, so the parent
moves *after* the record is made. Storing an absolute y would have been stale by
the parent's whole offset. Storing the offset from the parent's content origin
and adding the parent's then-current origin at read time is right for both, and
`#o8`/`#s8` in the corpus page is the case that says so.

**Horizontally the answer is the parent's content edge, not the containing
block's.** A positioned parent with `padding-left:25px` has its padding box —
the containing block — beginning at its border edge, while the flow would have
put the child 25px in. The two differ by the padding, and only the second is
the static position:

| page | parent | Chromium x | before | after |
| :--- | :--- | :---: | :---: | :---: |
| `static2` `#h1` | `position:relative;padding-left:20px` | 20 | 0 | 20 |
| `static2` `#h2` | plain parent, `margin-left:30px`, inside a positioned grandparent | 30 | 0 | 30 |
| `static3` `#w2` | parent with `margin:8px`, no positioned ancestor at all | 8 | 0 | 8 |

**The static position is the top of the margin box.** `#v2` carries
`margin-top:5px;border:4px;padding:6px` after a 30px block: Chromium puts its
content box at 92 = 77 + 5 + 4 + 6, so the margin box sits on the cursor and
the margin, border and padding all fall inside it. A fix that placed the border
box on the cursor would have been 5px out on every bordered box.

## How it was verified

`make reference-diff` grades every `id`-bearing element's content box against
Chromium 158. The corpus page grew from the shape that passes either way to the
shapes that separate the two answers — a box after a block, after a pending
margin, with a margin and border of its own, after a float, in a parent with
padding, in a parent that is not the positioned ancestor, inside an absolute box
— and the shape the task names, an absolute box after **text**, whose line has a
stated height inside a stated width so that no glyph advance can move an edge
the page measures. Every box on it agrees exactly, with no slack asked for:

```
make reference-diff
  agrees  abspos-static: 19 boxes        # was 4
  30 pages measured, 180 boxes graded: 30 pages agree with Chromium, 0 boxes disagree
```

`tests/suites/774-absolutely-positioned-boxes-with-no-offsets-take-their-static-position.cpp`
runs ten cases and each expectation is the Chromium 158 value for the same
page: the cursor after one block; a pending bottom margin that adds rather than
collapses; the box's own top margin; border and padding falling inside the
static position; a 90px float that does not raise the cursor; the two
containing-block-is-not-the-parent cases; an absolute box inside an absolute
box; and the control that a box *stating* an offset still takes it — `top:0` at
the top of its containing block, `right:0` anchored to the right edge with its
unstated vertical axis still at the static position.

```
make suite SUITE=tests/suites/774-...cpp
  absolutely_positioned_boxes_with_no_offsets_take_their_static_position... PASSED
make test
  All 787 engine test suites passed successfully!
```

Five reftest pairs the engine painted apart now agree, and none that agreed
before has moved:

```
python3 tools/reftests/run_reftests.py --binary build/litebird
  502 pairs from 808 pages rendered once each: 329 agree, 173 disagree
  ledger: 178 recorded, 173 this run — 0 new, 5 fixed
  FIXED css-backgrounds/background-origin-002.html
  FIXED css-backgrounds/background-origin-003.html
  FIXED css-backgrounds/background-origin-004.html
  FIXED css-backgrounds/background-origin-005.html
  FIXED css-backgrounds/background-origin-007.html
```

The task named `-002`, `-003` and `-005` and said the other pairs "will show
what remains". `-004` and `-007` moved too; `-006`, `-008` and
`css3-background-origin-border-box` did not, and are still in the ledger.

## What is still open

**The task's own repro still does not match Chromium, and not because of this
fix.** `#c` is now at `y=36` where Chromium says 51. The 15px is entirely the
paragraph: the engine's user-agent sheet gives `p { margin: 8px 0 }`
(`src/css/StyleResolver.cpp`, in the UA cascade) where the HTML standard's
rendering rules and Chromium both give `1em`, 16px at the default size. The
paragraph's top margin collapses with the body's 8px, so the paragraph starts at
8 instead of 16, and its bottom margin is 8 instead of 16: 8 + 20 + 8 = 36
against 16 + 19 + 16 = 51. A plain `<div style="margin-top:16px">` in the same
place agrees to the pixel, which is what says the defect is the `p` rule and
not the flow. That is one line in a file this row does not hold, so it is left
for the row that does.

**An absolutely positioned box with `width:auto` does not shrink to fit.**
§10.3.7 gives it the width of its content; the engine gives it the whole
containing block. This is *not* the static position and is not caused by this
fix — `left:0` stated makes no difference, and `#r1` and `#r2` below are 595px
wide against Chromium:

```
<div id="r1" style="position:absolute;height:20px;left:0">wide content here indeed</div>
  w 800 vs 204.688
<div id="r2" style="position:absolute;height:20px">wide content here indeed</div>
  w 800 vs 204.688
```

It is the next row in the same function: `box->layout(cb.width, cb.height)` is
called with the containing block's width as the available width, where a box
solving its own width needs `width_fit_content`.

**An out-of-flow box inside an inline formatting context** is skipped by the
inline loop (`src/layout/LayoutBox.cpp`, the `has_inline_content` pass) as well
as by the block loop, so no static position is recorded for it and it keeps the
old behaviour. `<p>text<span style="position:absolute">…</span></p>` is that
case. It needs the inline pass to report where the line had got to, which is a
different kind of record from a block cursor.