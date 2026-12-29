# A flex container lays its items out in document order: `order` is read, and never places an item

`order` is parsed and computed (`StyleResolver`), and the baseline an
`inline-flex` box reports already reads it (Phase 1546), but `layout_flex`
takes the children in document order. A flex item's `order` moves it in the
main axis in browsers (CSS Flexbox 1 §5.4), and here it does not.

Measured on 3 December 2026 in a `16px/20px serif` body, a 300px wide row
`display: flex` holding three `div`s of `height: 10px`, in Chromium 158.0.8127.0
and in the engine on `main` at `786f5e2`:

| the items, in order | Chromium 158 `x` | the engine `x` |
| :--- | :--- | :--- |
| `order:2` 50px, then `order:1` 30px | 30, then 0 | 0, then 50 |
| `order:1` 50px, `order:1` 30px, then `order` 0 of 20px | 20, 70, 0 | 0, 50, 80 |
| `row-reverse`: `order:-1` 50px, plain 30px, `order:1` 20px | 250, 220, 200 | 250, 220, 200 |

The `row-reverse` case already agrees: the reversed list is the one the engine
places, and an item with a larger `order` goes to the end of it in both.

## What is open

- The order of items in a line, in the main axis, for a row or a column,
  and for `flex-wrap` (the line breaking follows the order too).
- The order the items are painted and hit-tested in, which follows the same
  list.
- Not part of this task: `align-self: baseline` and `align-items: baseline`
  (placement on the item baseline), and an `inline-flex` box's baseline rule,
  which Phase 1546 settled.

## Files

`src/layout/LayoutBox.cpp` (`layout_flex`, and the in-flow item list it uses),
`tests/suites/`

## Described in

CSS Flexbox 1 §5.4 (`order`) and §9.3 (the order of items in a line);
`docs/phases/1546-an-inline-flex-box-is-aligned-by-its-first-items-baseline.md`,
which read `order` for the baseline and left its placement open.

## Note

The engine's own answer to `getComputedStyle(item).order` is correct already
(`2`); the defect is placement only. Verify placement, not the computed value.
