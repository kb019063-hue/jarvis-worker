# Phase 1355: A scroll offset moves what the box holds

Roadmap Wave 3 row 19 (*`overflow: auto` actually scrolls*), the scrolling half
of it, [finding 1355](../findings/1355-the-offset-was-a-number-nobody-kept.md).
Phase [1295](1295-a-box-answers-the-area-it-would-scroll.md) made a box answer
the area it *would* scroll; this phase makes it scroll there.

## What was wrong

```cpp
E.accessor("scrollTop", [](Realm&, Element&) { return num(0); }, [](Realm&, Element&, const JsValue&) {});
E.accessor("scrollLeft", [](Realm&, Element&) { return num(0); }, [](Realm&, Element&, const JsValue&) {});
for (const char* name : {"scrollIntoView", "scroll", "scrollTo", "scrollBy", ...}) {
    E.method(name, 0, [](Realm&, Element&, Args) { return undefined(); });
}
```

Two getters that were constants, two setters that stored nothing, and four
methods declared at arity 0 that threw nothing away because they were handed
nothing. A page could ask a box how big it was and not move it a pixel. The last
two checks of Phase 1295's suite recorded that state, and this phase is why they
had to be mended.

## What a scroll offset is

CSSOM View §7: the offset is a number of **CSS pixels the box keeps**, clamped to
what it can scroll — `scrollWidth`/`scrollHeight` minus
`clientWidth`/`clientHeight`, which is why the clamp and the getters are computed
in one place (`scroll_area`, which is also what `scrollWidth`/`scrollHeight`
answer, trailing padding, zoom division and all).

Nothing in the layout moves. §6.1 answers `getBoundingClientRect` in viewport
coordinates, so the offset is *applied* where a descendant is measured:
`getBoundingClientRect` and `getClientRects` subtract every ancestor's offset,
converted back from CSS pixels to the layout's zoomed pixels. That is what a
browser's scroll offset is too — a paint-time translation, not a re-layout.

Four rules, measured in Chromium `158.0.8127.0` on 22 December 2026 on a page of
sized `div`s (no text, so no font's metrics enter any of them):

| page | Chromium 158 | `main` | this head |
| :--- | ---: | ---: | ---: |
| `100x100` box, `overflow:hidden`, 300px child; `scrollTop = 50`, child's `y` | `-50` | `0` | **`-50`** |
| the same, `scrollTop = 5000` | `200` | `0` | **`200`** |
| the same, `scrollTop = -30`, then `NaN` | `0`, `0` | `0`, `0` | **`0`, `0`** |
| `overflow:visible`, 300px child, `scrollTop = 50` | `0` | `0` | `0` |
| `overflow:hidden`, content that fits, `scrollTop = 50` | `0` | `0` | **`0`** |
| `100x100` box, 300px child; `scrollLeft = 120`, child's `x` | `-120` | `0` | **`-120`** |
| `scrollLeft = 120` then `scrollTo({top: 40})` | `120x40` | — | **`120x40`** |
| `scrollTo(5)` (a number, not a pair) | unchanged | — | **unchanged** |
| `scrollBy(10, 10)` from `120x40` | `130x50` | — | **`130x50`** |
| three assignments, two of them to the same new value | one `scroll` each change | none | **one each change** |

The fourth rule is the one worth naming: **a member the caller left out is not a
member**. `scrollTo({top: 40})` leaves `scrollLeft` at 120, and `scrollTo(5)` —
one number, which WebIDL converts to `ScrollOptions` with no members in it —
moves nothing at all. The first version of this phase read a missing member as
0, which Chromium answered against.

A box that is not a scroll container keeps 0 whatever is assigned: `visible` and
`clip` are not scroll containers, `hidden` is (programmatically). The document
element keeps its offsets on its `Document`, which is the viewport scroll
`window.scrollY` already read.

## The event

One `scroll` at the element, for each change, as a **task** — Chromium fires it
at the next rendering step, so the listener sees the assignment. An assignment
that changes nothing fires nothing. `run_until_idle` in the suite is what lets
the tasks run before the counter is read.

## Still open

- **`behavior: "smooth"` arrives at once.** There is no animation clock to spread
  it over, so a synchronous read after the call answers the new offset where
  Chromium answers the old one until frames run.
- **`scrollIntoView`** is still a no-argument no-op: it must scroll the
  element's scrollable ancestors, which needs this phase's offsets *and* the
  viewport's.
- **Nothing is painted at an offset.** The terminal renderer draws the layout's
  boxes; a scrolled container's descendants are measured moved but drawn where
  the flow put them, and nothing clips to the container's padding box.
- **RTL's leftward overflow** is not scrolled: a right-to-left scroll container's
  origin is its right edge, and this phase keeps a leftward offset of 0 (the area
  Phase 1295 measured is also still only the bottom-right extent).
- **A long unbreakable word** still does not reach the scrolling area (Phase
  1295's open line), so a box of text cannot be scrolled as far as a browser
  scrolls it.
