# `matchMedia` and a sheet's `media` ask a window 1024 by 768, where the page is laid out 800 by 600

**Done in Phase 949** ([phase](../phases/949-matchmedia-honours-not-only-and-refuses-the-unknown.md),
[finding](../findings/949-not-was-read-as-nothing-and-everything-unknown-matched.md); the row struck by
[#985](https://github.com/kb019063-hue/jarvis-worker/pull/985)): the landing watch's
second matrix caught the constant window among what its first cut lost, and the evaluator behind
`matchMedia` and a sheet's `media` asks the page's own viewport now — the realm's, the start-up screen only
where there is no realm — so the three who ask (`matchMedia`, the sheet's `media` list, the `@media` the
parser already answered) ask the same window the page is laid out in. The row's whole measured table answers
as Chromium answers; the row's own probe, on `main` at `a7a3bcee`, at 800 by 600:

```
printf '<!doctype html><style media="(min-width: 900px)">#e{color:rgb(105,0,0)}</style><style media="(max-width: 850px)">#f{color:rgb(0,105,0)}</style><div id=e>ee</div><div id=f>ff</div>' > /tmp/vp.html
printf 'console.log(innerWidth, matchMedia("(min-width: 900px)").matches, matchMedia("(max-width: 850px)").matches, getComputedStyle(document.getElementById("e")).color, getComputedStyle(document.getElementById("f")).color);' > /tmp/vp.js
build/litebird --run-script /tmp/vp.js /tmp/vp.html     # 800 false true rgb(0, 0, 0) rgb(0, 105, 0)
```

Nothing is left of the row. What the table measured before, on 7 and 8
December 2026:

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

**Was still open before Phase 949:** every row but the first two and the
ninth: one size, the viewport's, for the three who ask.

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
