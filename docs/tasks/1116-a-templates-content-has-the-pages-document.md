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

**Done in Phase 1118** ([phase](../phases/1118-a-templates-content-has-its-own-document.md),
[finding](../findings/1118-the-html-parser-never-gave-a-templates-content-its-document.md),
suite `tests/suites/1118-a-templates-content-has-its-own-document.cpp`):
every `<template>`'s `content` belongs to its owner's associated inert
`template_document()` across HTML/XML/quirks/fragment parsing, nested
`<template>`s (`template_document()` is idempotent and `"application/xml"`
on non-HTML documents), `cloneNode`, `importNode`, and `adoptNode` (firing
`adoptedCallback` in shadow+template-including tree order with each
template subtree's `(old_tdoc, new_tdoc)`), and
`load_image_and_animation_for_element` returns `nullptr` for any
windowless document (`is_windowless()`) so `drawImage`, `OffscreenCanvas`,
`createPattern` (#1108's `owner->has_window()` guard removed),
`createImageBitmap`, and `LayoutTree` never treat a windowless `<img>` as
loaded (`pld`: `main 41` -> `23`, `mended 18, LOST 0`).

**Done in Phase 1170** ([phase](../phases/1170-inserting-a-document-fragment-adopts-its-children.md),
[finding](../findings/1170-inserting-a-fragment-adopted-the-fragment-and-replacement-skipped-adoption.md),
suite `tests/suites/1170-inserting-a-document-fragment-adopts-its-children.cpp`):
found by the landing session on the page that tried #1118 (`tp`, note
7712811321 in #1118; wrong on `main` before it and with it alike),
`host.appendChild(template.content)` no longer adopts the
`DocumentFragment` itself (`template.content.ownerDocument` stays the
inert template document across all 17 DOM insertion and replacement
entry points, whether empty or non-empty, so what is put into that
template afterwards stays inert), while moved children and cross-document
nodes run `adopt_node` across `insert_node`, `nodes_from_arguments`,
`replaceChild`, `replaceWith`, and `replaceChildren` (`tp`: `main 19` ->
`18`, `mended 1, LOST 0`; `fp`: `main 43` -> `0`, `mended 43, LOST 0`).

**Still open:** `complete`, which is never `true` here in a page that a
script runs (`pld`: 16 lines; setting `src` synchronously leaves
`complete === false` on that turn, as `tests/canvas/1108-lander-pla.js`
`ATONCE` checks, and transitions to `true` asynchronously once loaded).
