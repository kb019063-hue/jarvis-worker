# Phase 1408: A sticky box sticks to the page's own scrollport

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls, `position: sticky`
robustness*), the part every real page uses,
[finding 1408](../findings/1408-the-page-could-not-scroll-itself.md). Phase
[1367](1367-a-sticky-box-sticks-to-its-scrollport.md) made a sticky box stick to
its nearest clipping ancestor; this phase gives the page itself one.

## What was wrong

Two halves of the same hole:

```cpp
for (const char* name : {"alert", "print", ..., "scroll", "scrollTo", "scrollBy", ...}) {
    I.method(name, 0, [](Realm&, Args) { return undefined(); });   // arity 0, and nothing done
}
```

`window.scrollTo` was a no-argument stub, so a page could not scroll itself; and
`sticky_shift` returned no shift at all when no ancestor clipped, so a sticky
header — the one shape nearly every page has — sat where the flow put it and
scrolled away:

| page with a `top: 10px` header and 2000px under it | Chromium 158 | before | this head |
| :--- | ---: | ---: | ---: |
| `window.scrollY` 0 | `10` | `0` | **`10`** |
| 100 | `10` | `0` | **`10`** |
| 500 | `10` | `0` | **`10`** |
| 1420 (the clamp) | `10` | `0` | **`10`** |

## The window's offsets

`window.scroll`, `scrollTo` and `scrollBy` move the document's offsets with the
rules `Element.scrollTop` already follows (Phase 1355): a pair, or one
`{left, top}` dictionary whose **absent members do not move the page**
(`scrollTo({top: 250})` leaves `scrollLeft` alone, `scrollTo(5)` moves nothing
because one number is an empty `ScrollOptions`), `scrollBy` adding, a
non-finite or negative value 0, and the clamp the root's own accessor uses — its
scroll area minus the viewport. The area is the *same* `scroll_area` the
`scrollWidth`/`scrollHeight` getters answer: it moved out of an anonymous
namespace into the bindings' header so the window calls the one definition rather
than a copy of it.

## The viewport as a scrollport

With no clipping ancestor, the viewport is the scrollport. Its sticky view
rectangle is the viewport **in page coordinates** — the document's own scroll
moves it, and the rects the shift feeds already have that offset subtracted — and
the box's own containing block still ends the travel: a header pinned in a 300px
section is released at `-120` once the page has scrolled 400, which is
`300 - 20 - 400`, exactly as Chromium answers. Both axes: a `left: 20px` box
holds at `x: 20` under a 500px horizontal scroll.

Nine lines of Chromium `158.0.8127.0` agreement — the four above, the release,
the dictionary form, `scrollBy`, one number moving nothing, the clamp, and
`document.documentElement.scrollTop` still working alongside it.

## Still open

- **`window.scrollTo` fires no `scroll` event**, on the document or the window:
  the offsets move and the listeners hear nothing. Chromium fires one at the
  document for each change, as a task.
- **Nothing is painted at a scroll offset, a sticky shift or the page's own
  scroll** — the terminal renderer draws the layout's boxes (Phase 1367's open
  line, unchanged here).
- **`scrollIntoView`** is still a no-argument no-op: it must scroll the box's
  scrollable ancestors *and* the viewport, which this phase is the second half of.
- **`behavior: "smooth"`** arrives at once, and **RTL's leftward origin** keeps a
  leftward offset of 0 (Phase 1355's open lines).
