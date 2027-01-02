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

**Done in Phases 1667, 1696 and 1791**
([phase](../phases/1667-a-flex-container-places-its-items-in-document-order.md),
[finding](../findings/1667-a-flex-container-places-its-items-in-document-order.md),
[phase](../phases/1696-a-flex-container-paints-its-items-in-order.md),
[finding](../findings/1696-a-flex-container-paints-its-items-in-document-order.md),
[phase](../phases/1791-a-flex-containers-items-take-their-order-in-every-direction.md),
[finding](../findings/1791-task-1667-was-done-twice-and-stayed-open.md)):
placement in order-modified order (1667), the same list painted
(1696), and the boundaries neither held — column, column-reverse,
wrap, wrap-reverse, column-wrap and rtl — measured and held by the
1791 suite, all already correct on `main`; no engine change was
needed.

Hit-testing in that order remains wherever `elementFromPoint`
itself is tracked (it answers `null` engine-wide today; task
1696's note), `order: calc(...)` is the `<integer>` calc row's
(task 1237), and baseline placement of flex items was never this
task's to do.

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
