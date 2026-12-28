# Phase 1468: A sticky box is clamped to its containing block's content box

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls, `position: sticky`
robustness*), the clamp that
[finding 1468](../findings/1468-the-clamp-read-the-padding-box.md) found. Phase
[1367](1367-a-sticky-box-sticks-to-its-scrollport.md) made a sticky box clamp to
its containing block; this phase says which edge of that block.

## What was wrong

`sticky_shift` clamped the box to `block->padding_box()`, the containing block's
border box less its border. The containing block of a sticky box is the content
box of its parent (CSS Position 3 §3.4), so the parent's padding was travel the
box did not have. A border was right, which is why nothing looked wrong until a
padding was set.

| 400px parent, `padding-top: 120px`, child `bottom: 0`, 40px tall, in a 100px scroller | Chromium 158 | before | this head |
| :--- | ---: | ---: | ---: |
| `scrollTop` 0 | `120` | `60` | **`120`** |
| 20 | `100` | `60` | **`100`** |
| 60 | `60` | `60` | **`60`** |

The bottom edge did the same with `padding-bottom: 100px` and `top: 0`: Chromium
releases the box at `-20` when the scroller is at 280 and at `-40` at the end
(300), where this engine held it at `0` all the way.

## The change

`content_box_of` takes the containing block's padding box and removes its
padding, and `sticky_shift` uses it for the block in both the scroller branch
and the page branch. A block that *is* the scrollport keeps its scroll area, as
Phase 1367 measured it.

## Agreement with Chromium

- The 242-case grid (heights 40, 90, 130 and 180; `top`, `bottom` and both;
  containing blocks 400px; padded flow offsets 0 and 120; scrollers 60 and 100)
  had **24 differences** before and **0** after.
- A nine-offset probe of the padding-top and padding-bottom cases matches at
  every offset.
- A border-top control gives `120, 100, 60` in both engines, before and after.
- The page's own scrollport (Phase 1408) gives the same numbers before and after,
  so the change does not reach it.

Suite `tests/suites/1468-a-sticky-box-is-clamped-to-its-content-box.cpp` checks
eight of these: it fails with the old clamp (four of eight checks off) and passes
with the fix.

## Still open

- **The page's scroll range ignores the root's padding-bottom.** A page with
  `html { padding-bottom: 200px }` and a 600px body has `scrollHeight` 650 here
  and 850 in Chromium, so `scrollTo` stops 200px short. This is the page's scroll
  area, not the sticky clamp, and it is not claimed here.
- **Nothing is painted at a sticky shift** (Phase 1367's open line, unchanged).
- **A sticky box in an `inline-block` with padding** is not probed here; the
  clamp for inline-level containing blocks is unchanged.
