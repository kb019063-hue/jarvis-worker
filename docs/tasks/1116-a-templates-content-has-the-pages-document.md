# A template's content has the page for its document, and an image in it is drawn as if it had loaded

Found by the landing session on 14 December 2026 on the page that tried
#1108 (`createPattern` on both kinds of context; Virel), and older than
it: `main` at `616a750` answers so without #1108. In Chromium 158 the
content of a `template` belongs to a document of its own that has no
browsing context, and an image there never loads.

`i` is the `img` of `<template><img></template>`, reached as
`template.content.querySelector('img')`, with `i.src` set to a 2 by 2 PNG
as a `data:` URL; or an image made by
`template.content.ownerDocument.createElement('img')` with the same
`src`. Asked 300 ms later:

| | Chromium 158 | here |
| :--- | :--- | :--- |
| `i.ownerDocument === document` | `false` | `true` |
| `context.createPattern(i, 'repeat')`, `'no-repeat'` | `null` | a `CanvasPattern` |
| the first pixel of a fill with that pattern | no pattern | `255,0,0,255` |

**Landed with #1108 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make"):
#1108 takes an empty repetition for `repeat`, as the browser does, and so
`createPattern(i, '')` and `createPattern(i, null)` give the same pattern
for these two images, where `main` answered `null` only because it took
an empty repetition for a bad one. Four cases, eight lines of the page's
209 (72 mended). The control is the table above: `main` already gives
the pattern for `'repeat'`. The page, `pld`, and all its answers are in
the note of that day in #1108 (7690292484).

#1108 answers `null` at `createPattern` for an image whose document has
no window (`createHTMLDocument`, `DOMParser`, `createDocument`): there
the engine has the picture too (`draw_source_from` decodes a `data:` URL
whatever the document), and `drawImage` with such an image was not asked.

**Still open:** a template's content in a document of its own, without a
window; an image of a document without a window that does not load, so
that `drawImage` and `createPattern` need no guard of their own; and
`complete`, which is never `true` here in a page that a script runs
(the same page: 16 lines).
