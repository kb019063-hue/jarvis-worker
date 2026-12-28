# The page's scroll area is never smaller than the viewport

**The page's scroll area is never smaller than the viewport**: the root element's
`scrollWidth` and `scrollHeight` are at least the viewport's, as Chromium 158
floors them, where this engine answered the root's padding box — a short page's
`document.documentElement.scrollHeight` is the viewport's height, and an
`html` narrower than the viewport still scrolls to its width — **Phase 1518**
([phase](../phases/1518-the-page-s-scroll-area-is-never-smaller-than-the-viewport.md),
[finding](../findings/1518-the-root-is-floored-at-the-viewport.md)).

Still open beneath it: an absolutely positioned box whose containing block is the
initial containing block is left out of the root's overflow (a box at `top: 1500px`
answers `scrollHeight` 100 here and 1510 in Chromium 158).
