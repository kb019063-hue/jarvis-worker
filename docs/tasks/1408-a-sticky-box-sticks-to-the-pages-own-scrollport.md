# A sticky box sticks to the page's own scrollport

**A sticky box sticks to the page's own scrollport**: `window.scroll`,
`scrollTo` and `scrollBy` move the document's offsets, and a `position: sticky`
box with no clipping ancestor sticks to the viewport, its containing block still
ending its travel — **Phase 1408**
([phase](../phases/1408-a-sticky-box-sticks-to-the-pages-own-scrollport.md),
[finding](../findings/1408-the-page-could-not-scroll-itself.md)).

Still open beneath it: the document's `scroll` event, `scrollIntoView`, painting
at an offset or a shift, `behavior: "smooth"`, and RTL's leftward origin.
