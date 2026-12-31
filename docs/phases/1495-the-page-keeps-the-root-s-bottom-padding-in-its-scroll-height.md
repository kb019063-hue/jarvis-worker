# Phase 1495: The page keeps the root element's bottom padding in its scroll height

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls, `position: sticky`
robustness*): the page's own scroll area, which Phase 1408 made the window's
clamp. [Finding 1495](../findings/1495-the-root-is-a-scroller-on-its-block-axis.md)
found that the root element's bottom padding was dropped from it.

## What was wrong

`scroll_area` adds a box's trailing padding to its overflow only when the box
clips (`layout_clips`), as Phase 1295 measured for `overflow: auto` boxes. The
root element is the viewport and scrolls on its block axis, but it clips nothing,
so its bottom padding was left out whenever the page overflowed:

| `html { padding-top: 50px; padding-bottom: 200px }`, 600px body | Chromium 158 | before | this head |
| :--- | ---: | ---: | ---: |
| `scrollHeight` | `850` | `650` | **`850`** |
| `scrollTo(0, 1000000)` | `850 - viewport` | `650 - viewport` | **`850 - viewport`** |

Without padding-top, the page did not overflow the padding box and already
answered 800, so the case had gone unseen.

## The change

`scroll_area` treats the document element as a scroller on its block axis: its
bottom padding joins the overflow when the content overflows, exactly as a scroll
container's does. Its inline-end padding stays out, which is what Chromium 158
answers, and a plain `overflow: auto` box keeps both edges.

## Agreement with Chromium

Measured in Chromium 158 and in this engine, before and after:

- `html` padding 50px top and 200px bottom over a 600px body: `scrollHeight`
  850 (was 650), and the scroll clamp 250 at a 600px viewport (was 50).
- `padding-top: 50px; padding-bottom: 200px` over a 1000px body: `scrollHeight`
  1250 (was 1050), clamp 650 (was 450).
- Bottom padding 200px on the root, 100px on the body: `scrollHeight` 950 (was
  750), clamp 350 (was 150).
- `padding-right: 100px; padding-left: 20px` over a 1000px body: `scrollWidth`
  1020 in both, before and after: the inline-end padding stays out.
- A 100px `overflow: auto` box with `padding: 0 50px 50px 0` over a 300px child:
  350 by 350 in both, unchanged.

Suite `tests/suites/1495-the-page-keeps-the-root-s-bottom-padding-in-its-scroll-height.cpp`
checks six of these. It fails with the old `scroll_area` (three of six off) and
passes with the fix.

## Still open

- **The root's scroll height is not floored at the viewport.** A short page with
  a 100px body answers `scrollHeight` 100 here and 600 in Chromium 158 for a
  600px viewport; the padding box is the floor here, the viewport in Chromium.
  This is a separate task, not claimed here.
- **The inline-end padding of the root is left out in both engines**; why Chromium
  does so for the root and not for a box is not yet read from its source.
