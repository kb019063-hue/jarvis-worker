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

**Still open:** every row but the first two and the ninth: one size, the
viewport's, for the three who ask.

How it was seen:

```
printf '<!doctype html><style media="(min-width: 900px)">#e{color:rgb(105,0,0)}</style><div id=e>ee</div>' > /tmp/vp.html
printf 'console.log(innerWidth, matchMedia("(min-width: 900px)").matches, getComputedStyle(document.getElementById("e")).color);' > /tmp/vp.js
build/litebird --run-script /tmp/vp.js /tmp/vp.html     # 800 true rgb(105, 0, 0), where 800 false rgb(0, 0, 0)
build/litebird --dump-paint /tmp/vp.html                # "ee" Color: #000000 (or the body's): painted right
```

## Files

`src/js/DomBindings.cpp` (`evaluate_media_query`, whose `min-width`,
`max-width`, `min-height` and `max-height` are held against 1024 and 768),
`src/js/DomStyleBindings.cpp` (`media_text_matches`, and the
`viewport_width = 1024.0f` near line 4573), a suite of its own.

## Described in

CSSOM View §4 (`matchMedia` evaluates against the viewport); Media Queries
4 §4.1 (`width` is the width of the viewport); the trial of #870 in the
watch of 7 December (#915), and of its revert in the watch of 8 December
(#923).
