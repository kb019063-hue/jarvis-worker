# A frame's window does not follow its box: sized by CSS, hidden or resized it is 300 by 150, and its `device-width` is its own width

Found by the landing session on 13 December 2026 while it tried #924 (media
queries) on a page of frames, on `main` at `5da8354`: no pull request brought
it, and #924 does not mend it.

A frame's document is given its window once, when the frame is made, from the
`width` and `height` attributes of the `iframe` and nothing else
(`init_iframe_document_context` in `src/js/DomWindowBindings.cpp`: 300 by 150
unless an attribute says otherwise). The frame's box is not asked. So
`innerWidth`, `innerHeight`, `documentElement.clientWidth` and every media
query in the frame answer for a size the frame does not have:

| the frame | Chromium 158: `innerWidth` by `innerHeight` | `main` `5da8354` |
| :--- | :--- | :--- |
| `<iframe>` and nothing else | 300 by 150 | 300 by 150 |
| `width="500" height="400"` | 500 by 400 | 500 by 400 |
| `style="width: 250px; height: 700px"` | 250 by 700 | 300 by 150 |
| `style="display: none"` | 0 by 0 | 300 by 150 |
| `style="width: 100%"` in a page 800 wide | 800 by 150 | 300 by 150 |
| made as it is, then `style.width = "640px"`, `style.height = "480px"` | 640 by 480 | 300 by 150 |

The first two are right. A frame whose size comes from a style sheet, a frame
that is not rendered, and a frame whose size changes after it was made are
not.

Two more things in a frame, on the same page:

- `(device-width: 800px)`, `(device-height: 600px)` and
  `(device-aspect-ratio: 4/3)` are asked of the frame's own size by
  `matchMedia` and by an `@media` rule, where the device is the screen
  whatever the frame is (the browser: true in a frame of 300 by 150; `main`:
  false).
- A style element's `media` in a frame is asked of the page's window, not the
  frame's: in a frame of 300 by 150, `media="(width: 300px)"` does not reach
  and `media="(width: 800px)"` does.

**Done in Phase 1197** ([phase](../phases/1197-a-frames-window-follows-its-box.md),
[finding](../findings/1197-a-frames-window-follows-its-box.md)): a frame's
window and styles now follow its laid-out CSS content box (reporting `0x0` when
unrendered or detached, and updating on parent or frame resize), `device-*`
media features ask the top-level screen viewport, and `<style media>`,
`<link media>`, `adoptedStyleSheets`, shadow `:host`, `@media`, and
`matchMedia` all evaluate against the owning frame document and root screen.
Verified by `tests/suites/1197-a-frames-window-follows-its-box.cpp` against
Chromium 158.0.0; nothing of this row remains open.

## What a mend wants

The frame's window from its box: the content box the parent lays the `iframe`
out with (so the parent is laid out when the frame is asked), 0 by 0 for a
frame that is not rendered, and the new size when the box changes, with the
frame's media queries answered again. `device-*` from the screen.

The page: `mqd` in the landing session's note 7664731878 in #924
(`python3 tools/watch/getgen.py 7664731878 DIR`); its lines `its window` and
the lines of the four frames named above are wrong on `main` and say when this
is mended. 46 of that page's lines are right on `main` by chance: the door
asks the page's window, or a ratio that is not the frame's, and for those
queries the answer happens to be the one the frame's real size gives. They are
named there, and a mend of the frame's size keeps them.

## Files

`src/js/DomWindowBindings.cpp` (`init_iframe_document_context`),
`include/litebird/dom/Document.hpp` (`set_viewport_size`), the layout of a
replaced `iframe` in `src/layout/`

## Described in

#924, comment 7664731878 (13 December 2026), section 3 and its table
