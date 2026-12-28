# Phase 1269: A relatively positioned inline-block is moved by its own insets

Row `docs/tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md`
(the residue Phase 1175 left), [finding 1269](../findings/1269-the-inline-block-kept-the-lines-place.md).

## What was wrong

Phase 1175 gave the relative insets to a floated box, after it was placed and
its band made, and to an inline box's fragments, after the line's alignment and
bidi rewriting had put them where they paint. An **inline-block** was left out
of both. Its place is taken in a later pass -- `layout_inline_formatting_context`
reads each atomic inline's fragment and shifts the box to it -- and that pass
knew nothing of `left`, `top`, `right` or `bottom`, so the box stayed where the
line had put it:

| `<span style="display:inline-block;width:20px;height:10px">` at `font: 16px/20px monospace`, in a 400px block | Chromium 158 | `main` (`aaa30ff`) | this head |
| :--- | ---: | ---: | ---: |
| `position:relative;left:50px` | `50` | `0` | **`50`** |
| `position:relative;left:10%` | `40` | `0` | **`40`** |
| `position:relative;right:30px` | `-30` | `0` | **`-30`** |
| `position:relative;left:50px;right:30px` | `50` | `0` | **`50`** |
| `left:50px`, no `position` | `0` | `0` | `0` |
| a relative span of `left:20px` around a box of `left:30px` | `50` | `20` | **`50`** |

`--dump-layout` had the box at `x=0` in its block, where the browser has it at
`x=50`, and the same for a percentage inset, which resolves against the
containing block's 400px.

## What changed (`src/layout/LayoutBox.cpp`)

One block in the atomic-inline placement pass of
`layout_inline_formatting_context`, after the box is put where its fragment
says:

```cpp
if (frag.box->style->position == Position::Relative) {
    const auto [rdx, rdy] = relative_insets(*frag.box->style, dimensions.content.width, 0.0f);
    frag.box->shift_position(rdx, rdy);
    frag.box->relative_offset_x = rdx;
    frag.box->relative_offset_y = rdy;
}
```

It is the shift the float path applies at the same point in the rule -- the box
keeps the place the flow gave it and what is painted of it moves -- and the
offsets are recorded on the box so that the baseline reads of the boxes around
it (the inline-block's last in-flow line, an ancestor's bottom margin edge)
still come from the flow's place rather than from the painted one. The
percentage is resolved against this formatting context's content width, the
basis the float and the block paths use.

`right` and `bottom` move the box the other way, and a stated `left` wins over
`right`, as `relative_insets` already decided for every other box.

## What this settles in the row

- The row's boxes are the browser's now: the float's insets (Phase 1175), the
  inline box's (Phase 1175), and the inline-block's. Re-measured on this head
  against Chromium 158.0.8127.0, `position:relative;left:300px;top:40px` puts
  the block at `300, 40` in both engines, the float at `300, 40`, and the span
  at `300, 40` with `28.91 by 19` in the browser and `28.90 by 19` here (the
  font advance's hundredth).
- The row's second residue -- an inline box's vertical padding and border not
  reaching its rectangle -- is **already the browser's on this head**: a span
  with `padding: 3px; border: 2px solid` in a 20px line reads `29.27 by 29` at
  `y=15` in both. The fragment geometry the phases since 1175 landed fixed it;
  nothing in this phase touches it.
- So the row's title is struck through, and the row waits for the landing
  session's `--move-done`.

## Verified

- The probe page, both engines, one block per case: `tools/watch/chrome.sh`
  (Chromium 158.0.8127.0) and this build agree on every left edge in the table
  above, on the nested case's 50, and on the immovability of a box that is not
  relatively positioned.
- The new suite fails on `main`: with the block reverted it stops on its first
  assertion, `left_of("position:relative;left:50px") == 50.0f`, the box being
  at 0.
- What did not change: the flow. The word after the box stays on the line
  beside the box's flow place, the line keeps its 20px, and the block under it
  still starts at the line's bottom however far the box is moved.
- The vertical half is asserted as the difference an inset makes, never as a
  coordinate: an inline-block stands on the face's baseline, which is row 120's
  residue, so `top:5px` is `+5` and `bottom:4px` is `-4` whatever the face
  gives.

## Still open

- **The baseline's own fraction.** The inline-block's top is `5.54` here where
  Chromium has `5.00` in every case above, because the strut takes the face's
  own descent (`4.46` of a 20px line where the browser's is `5`): row 120 of
  the table, untouched by this phase and unchanged by it. A relative inset
  cannot be measured to a whole pixel until that row lands.

## Files

`src/layout/LayoutBox.cpp` (the atomic-inline placement pass),
`tests/suites/1269-a-relative-inline-block-takes-its-own-insets.cpp`,
`docs/tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md`

## Gates

```text
make test              all 1,125 engine suites passed; cross-origin suite 114 checks, 0 failures
make suite (this one)  passed
make -j2 asan-suite    passed (ASan + UBSan), this suite alone
```
