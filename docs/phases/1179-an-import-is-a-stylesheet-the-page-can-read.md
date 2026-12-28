# Phase 1179 — An `@import` is a stylesheet the page can read

- **Finding:** [1179 — What an import is](../findings/1179-what-an-import-is.md)
- **Task:** [A misplaced `@import` throws the wrong error](../tasks/853-a-misplaced-import-throws-the-wrong-error.md) (row 853)
- **Suite:** `tests/suites/1179-an-import-is-a-stylesheet-the-page-can-read.cpp`
- **Pull request:** `#1179`
- **Date:** 2026-12-17

## What the row asked

Phase 928 made a misplaced import report `HierarchyRequestError`, and Phase 1121
made the import a rule of the sheet with the interface CSSOM gives it. The row's
"Still open" then named what was left, and it was the half that matters to a
page:

> Valid imports inserted at a legal position are still refused: this engine has
> neither a CSSImportRule object nor stylesheet import loading.

The object had arrived by 1121. The loading had not, in either place a page
reads it. `CSSImportRule.styleSheet` was `null` for every import — the engine
said so in a comment, "Nothing is fetched here" — and, worse, an `@import`
written in a `<style>` element reached the cascade at all only through the
painting resolver, which builds its own flattened text and which script cannot
see. So this page:

```html
<style>@import "a.css";</style><p id=p>x</p>
```

painted from `a.css` and answered `getComputedStyle(p).color` from nothing —
`rgb(0, 0, 0)` where Chromium 158 answers the imported rule's colour. A page
whose CSS was inline therefore lived in two cascades that disagreed.

## What changed

1. **The rule owns the sheet it loaded** (`src/js/DomStyleBindings.cpp`):
   `SheetRule` keeps `import_sheet` (a `ParsedSheet` of the text the URL
   answered), `import_resolved` (the URL resolved against the sheet's base URL)
   and `import_tried`, so an import is read once and not on every computed
   style. `CSSImportRule.styleSheet` hands that sheet out as a
   `CSSStyleSheet`; it answers `href` (absolute), `ownerRule` and
   `parentStyleSheet`, and `ownerNode` is `null`, an imported sheet being no
   element's. A load that failed still has a sheet, and it holds no rules —
   which is what the browser answers, not `null`.
2. **The cascade walks it where the import stands** (`compute_block`'s `walk`):
   an import rule is the rules of the sheet it loaded, spliced at the import's
   place and under the import's own media list, which is why an
   `insertRule` through `CSSImportRule.styleSheet` is an edit the next
   `getComputedStyle` reads. A stack of the sheets being walked keeps a page
   that imports itself from walking forever.
3. **The text is read as written** (`DocumentStyles::load_stylesheet_text`):
   the sheet of a `<style>` or a `<link>` keeps its `@import` rules instead of
   being flattened into the fetching, and carries the URL its imports resolve
   against — the document base URL for a `<style>`, the sheet's own address
   after redirects for a `<link>`. `DocumentStyles::load_import_text` loads one
   import the way its sheet would; the depth limit is still four.
4. **`document.styleSheets` lists the linked sheets** (tree order, `<style>`
   and `<link rel="stylesheet">` together), and **`link.sheet` answers**
   (`src/js/DomHtmlBindings.cpp`, `link_is_a_sheet`): a stylesheet `rel`, an
   `href` to read, not `disabled`. A link that is none of those answers `null`
   and is not listed — Chromium 158's answer for a `rel="icon"` link, one with
   no `href`, and a disabled one.
5. **A `media="print"` link keeps its rules**: `load_stylesheet_text` does not
   consult the link's `media` attribute, because a sheet whose list does not
   match is still a sheet with rules and only the cascade skips it (Phase 857).

## Bite proof

Chromium 158, over `http`, one page at a time, `tools/watch/chrome.sh`'s driver
through a URL (`ask.cjs`, the same puppeteer-core and `@sparticuz/chromium`):

| the page | lines | `main` `97d3ec4` wrong | this head wrong |
| :--- | ---: | ---: | ---: |
| `page.html` — imports in a `<style>`, a link chain, a `print` import, a load that fails, a self-import, two links that are no sheet | 39 | 26 | 1 |
| `p2.html` — two imports of one URL, a two-query media list, an import inside `@media`, an import after a rule, `@layer` then an import | 23 | 10 | 0 |
| `p5.html` — an import of a sheet that imports another | 9 | 9 | 0 |

**Mended 35, LOST 0** of the 62 lines of the first two pages. The one line that
is not: a `cssRules` read of a sheet whose load failed, where Chromium throws
`SecurityError` (the sheet's origin is opaque) and this engine answers its
rules, of which there are none. That engine has no origin check on a sheet a
page may read; saying so is better than inventing one for a single case.

The suite fails on `main` at its first line — `cs('color')` — and passes here.

```text
make test                      all 1057 engine test suites passed; cross-origin suite 114 checks, 0 failures
make suite (this one)          passed
make diff-rules                200 cases, 7706 graded answers, 0 excluded, 0 disagreements, ledger exact
make render-conformance        77/78 and 41/41 pages match, 1 known failure as recorded; canvas 45016/45016
```

## What is still open

- **The loader's own media behaviour.** An `@import ... print` is walked under
  its query here; the painting resolver wraps the imported text in `@media`,
  which is the same answer by another road, and the two were not measured
  against each other.
- **`@import` with `layer()` and `supports()`.** CSS Cascading 5 §4.1 lets an
  import carry both. The prelude reader keeps the URL and the media list and
  drops the rest, so such an import is a sheet in the cascade's own layer. Not
  measured, not claimed.
- **A brace inside a quoted URL.** `@import "data:text/css,p{color:red}"` is
  dropped by this engine's prelude scanner, which does not look inside strings
  — the subset limit Phase 928 wrote down, still there. The suite
  double-encodes its data URLs so that it tests the import and not the parser.
- **`CSSImportRule.styleSheet` for a constructed sheet.** A constructed sheet
  takes no import at all (`replaceSync` drops one, `insertRule` refuses it with
  `SyntaxError`), so there is no sheet to hand back, and both references agree.

## Files

`src/js/DomStyleBindings.cpp` (`SheetRule`'s import fields, `walk`,
`resolve_import_sheets`, `sheet_of`, `document_style_sheets`, `styleSheet`,
`ownerRule`, `parentStyleSheet`), `src/css/DocumentStyles.cpp` and
`include/litebird/css/DocumentStyles.hpp` (`load_stylesheet_text`,
`load_import_text`, `document_base`), `src/js/DomHtmlBindings.cpp`
(`link.sheet`), `include/litebird/js/DomBindings.hpp`,
`tests/suites/1179-an-import-is-a-stylesheet-the-page-can-read.cpp`,
`tests/suites/1121-a-sheets-import-rule.cpp` (the one answer this phase
changes: a failed import's `styleSheet` is a sheet, not `null`),
`docs/tasks/853-a-misplaced-import-throws-the-wrong-error.md`
