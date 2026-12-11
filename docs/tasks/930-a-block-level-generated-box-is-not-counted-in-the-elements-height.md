# A block-level generated box is not counted in the element's height

**Still open:** the engine's layout lays every generated box out as an inline
run of text, whatever its `display`. The landing session found on 8 December
2026 at 19:56 UTC that `<div id=e>one</div>` with
`#e::before { content: "x"; display: block }` is `24px` high in Chromium
158.0.8127.0 and `12px` here, on `main` (`0870c98d`, and `85011f7c` after
it) and with #930 alike. A probe of eight elements on the merge of `main`
`85011f7c`, 20:07 and 20:35 UTC, agrees and adds what that page did not
show:

- `display: block` on a `::before` or a `::after`: `24px` in Chromium, `12px`
  here — the box's own line is not in the element. With `height: 30px` on the
  box: `42px` against `12px`. With `margin: 5px`: `29px` against `12px`.
- `display: inline-block` on the box: `12px` in Chromium, `21.7119px` here.
- An inline box, a float and an absolutely positioned box: the element's
  height is the same in both, and only the measure of the text differs.

Both `getComputedStyle(el).height` and `getBoundingClientRect().height` read
it, so it is the layout and not the reader: `generated_run` makes a text box
of the box's `content` whatever `display` says.

## Files

`src/layout/LayoutTree.cpp` (`generated_run`), `src/layout/` (the block and
inline formatting a generated box of its own takes)

## Described in

CSS 2.1 §9.2.1 (a block-level box in normal flow), §9.4.1 and §10.6.3 (the
height of a block formatting context); CSS Pseudo-Elements 4 §4.1;
`docs/phases/930-getcomputedstyle-answers-for-before-and-after.md`, §4

## Note

Not this phase's: Phase 930 answers the box's own computed style and its used
size, and changed nothing in the layout. A block-level generated box is in
its originating element's flow, before the element's children for `::before`
and after them for `::after`, and an inline-block one is an atomic inline
with its own size: both need a layout box of the box's own instead of a text
box. Start from what the box's computed `display` says.
