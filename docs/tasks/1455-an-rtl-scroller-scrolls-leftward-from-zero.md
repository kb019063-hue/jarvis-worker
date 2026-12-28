# An RTL scroller scrolls leftward from zero

**An RTL scroller scrolls leftward from zero**: a box whose own computed
`direction` is `rtl` keeps its horizontal offsets on the negative side —
`scrollLeft = 100` stays `0`, `-100` is `-100`, the clamp is minus the scrollable
width — through `scrollLeft`, `scroll()`, `scrollTo()`, `scrollBy()` and
`scrollIntoView`, and the **page**'s side is its body's direction, not the root
element's — **Phase 1455**
([phase](../phases/1455-an-rtl-scroller-scrolls-leftward-from-zero.md),
[finding](../findings/1455-the-offsets-had-only-one-side-of-zero.md)).

Still open beneath it: nothing is painted at a negative offset,
`scrollIntoView`'s horizontal deltas are measured rightward, and a sticky box has
no leftward sticky view rectangle.
