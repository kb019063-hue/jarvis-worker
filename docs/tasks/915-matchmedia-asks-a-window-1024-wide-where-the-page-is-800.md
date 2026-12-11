# `matchMedia` and a sheet's `media` ask a window 1024 by 768, where the page is laid out 800 by 600

The page is laid out in a viewport 800px wide and 600px high: `innerWidth`
and `innerHeight` say so, a block is 800 wide, and an `@media` rule is
applied by that width in layout, in paint and in `getComputedStyle`. The
evaluator behind `window.matchMedia()` and behind a sheet's `media`
attribute as `getComputedStyle` reads it asks another window, 1024 by 768
(`src/js/DomBindings.cpp`, "as jsdom's"). So a script and the page it runs
in disagree about the width. Measured on 7 December 2026 by the landing
session against Chromium 158 at 800 by 600, on `main` at `08cf868`, and
again on 8 December with Phase 870 reverted (#923):

| asked | here | Chromium |
| :--- | :--- | :--- |
| `innerWidth`, `innerHeight` | 800, 600 | 800, 600 |
| `@media (min-width: 900px)`, painted and read | does not apply | does not |
| `matchMedia('(min-width: 900px)').matches` | `true` | `false` |
| `matchMedia('(max-width: 850px)').matches` | `false` | `true` |
| `matchMedia('(min-height: 700px)').matches` | `true` | `false` |
| `matchMedia('(width: 1024px)').matches` | `true` | `false` |
| `matchMedia('(width: 800px)').matches` | `true`, as for any width: `width` with no `min-` or `max-` is not read | `true` |
| `<style media="(min-width: 900px)">`, as `getComputedStyle` reads it | applies | does not |
| the same sheet, painted | does not apply | does not |
| `<style media="(max-width: 850px)">`, as `getComputedStyle` reads it | does not apply | applies |

`matchMedia('(max-width: 768px)')` is how a script chooses the narrow
layout, and here it answers for a window the page does not have: the rules
of the sheet say narrow and the script says wide.

**Fixed in Phase 924:** the document's default viewport is 800 by 600;
`matchMedia` and media attributes use that document viewport, and `@media`
computed-style evaluation uses the same dimensions. The 71-query Chromium
158 regression trial includes exact width/height, range, media-attribute,
computed-style, and paint checks: 0 lost cases on the PR tree. The focused
suite also checks a resized 400 by 300 document so viewport-relative lengths
are evaluated from the active viewport rather than a hard-coded size.

How it was seen:

```
printf '<!doctype html><style media="(min-width: 900px)">#e{color:rgb(105,0,0)}</style><div id=e>ee</div>' > /tmp/vp.html
printf 'console.log(innerWidth, matchMedia("(min-width: 900px)").matches, getComputedStyle(document.getElementById("e")).color);' > /tmp/vp.js
build/litebird --run-script /tmp/vp.js /tmp/vp.html     # 800 true rgb(105, 0, 0), where 800 false rgb(0, 0, 0)
build/litebird --dump-paint /tmp/vp.html                # "ee" Color: #000000 (or the body's): painted right
```

## Files

`include/litebird/dom/Document.hpp` (the default viewport),
`src/js/DomBindings.cpp` and `src/js/DomWindowBindings.cpp` (`matchMedia`),
and `src/js/DomStyleBindings.cpp` (sheet media and `@media` computed-style
matching). Regression coverage is in the Phase 924 suite.

## Described in

CSSOM View §4 (`matchMedia` evaluates against the viewport); Media Queries
4 §4.1 (`width` is the width of the viewport); the trial of #870 in the
watch of 7 December (#915), and of its revert in the watch of 8 December
(#923).
