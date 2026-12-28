# The page's scroll height keeps the root element's bottom padding when the page overflows

**The page's scroll height keeps the root element's bottom padding when the page
overflows**: `document.documentElement.scrollHeight` and the page's scroll clamp
add the root's trailing bottom padding once the content overflows, as Chromium 158
does for a scroll container's, where this engine dropped it because the root is
not a clipping box — **Phase 1495**
([phase](../phases/1495-the-page-keeps-the-root-s-bottom-padding-in-its-scroll-height.md),
[finding](../findings/1495-the-root-is-a-scroller-on-its-block-axis.md)).

Still open beneath it: the root's scroll height is not floored at the viewport
(a short page answers its own height where Chromium answers the viewport's).
