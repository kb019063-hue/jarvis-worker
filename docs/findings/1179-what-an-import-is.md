# Finding 1179 — What an import is

- **Phase:** [1179 — An `@import` is a stylesheet the page can read](../phases/1179-an-import-is-a-stylesheet-the-page-can-read.md)
- **Task:** [A misplaced `@import` throws the wrong error](../tasks/853-a-misplaced-import-throws-the-wrong-error.md) (row 853)
- **Suite:** `tests/suites/1179-an-import-is-a-stylesheet-the-page-can-read.cpp`
- **Date:** 2026-12-17

## Root cause

Two cascades, and the import in neither.

The painting path (`DocumentStyles::build_resolver`) fetches a sheet, expands
its leading `@import`s into text — depth four, media wrapped, referrer policy
carried — and parses that text into the resolver. The object model's path
(`sheet_of`) parses the element's own text into a `ParsedSheet` and reads its
rules. For a `<link>` the second path called into the first and took its
*expanded* text, so the imported rules arrived with the sheet and applied. For
a `<style>` it took the element's text as written, which still held the
`@import` as a rule whose rules were nowhere:

```js
// <style>@import "a.css";</style> where a.css is p { color: rgb(1, 2, 3) }
getComputedStyle(p).color   // main: rgb(0, 0, 0)   Chromium 158: rgb(1, 2, 3)
```

and the same import answered `cssRules[0].styleSheet === null`, because the
rule was a rule and nothing else. `document.styleSheets` was built by a walk
that named `<style>` alone, so a linked sheet was not in the list a page reads
to find its sheets, and `HTMLLinkElement.sheet` was a getter that answered
`null` for every link.

## What the browser answers

Chromium 158, asked over `http` on pages of the shapes a page has — 39, 23 and
9 lines:

- An import in a `<style>` applies, in the order it stands, before the sheet's
  own rules; an import of an import applies too, an import with a media list
  applies only when the list matches, and an import that fails applies nothing.
- `CSSImportRule.styleSheet` is a `CSSStyleSheet`: `cssRules` are the imported
  rules, `href` is the URL resolved, `ownerRule` is the rule, `parentStyleSheet`
  is the sheet the rule is in, `ownerNode` is `null`. **A failed load still has
  a sheet**, with no rules; reading its `cssRules` throws `SecurityError` for a
  cross-origin or failed sheet, which is an origin rule and not an import rule.
- Two imports of one URL are two rules with two sheets (`cssRules` of each is
  the same text; the objects are not the same object).
- `document.styleSheets` holds `<style>` and `<link rel="stylesheet">` in tree
  order, and a link is in it when it has a stylesheet `rel`, an `href`, and not
  `disabled` — a `rel="icon"` link, one with no `href` and a disabled one are
  not, and their `.sheet` is `null`. A `media="print"` link *is* listed and
  *has* its rules; only the cascade skips it.
- `link.sheet` is the same object `document.styleSheets` hands out.
- An `insertRule` through an imported sheet changes what `getComputedStyle`
  answers, and deleting the import rule from the parent sheet takes the whole
  sheet out of the cascade.

## What was measured, and what is left

Of 62 lines on those pages, `main` differed from the browser on **36**; this
head differs on **1** and mends 35, losing none. The one is the `SecurityError`
above: this engine has no origin check on a sheet a page reads, and gives the
sheet's (empty) rule list instead. Two shapes were not asked: an import
carrying `layer()` or `supports()`, and an import of a URL containing a brace
inside its quotes — the second is the prelude scanner's subset limit from Phase
928, unchanged here.

## Where the change is

`src/js/DomStyleBindings.cpp` — `SheetRule::import_sheet` / `import_resolved` /
`import_tried`, `resolve_import_sheets` (loads each import once, four deep,
cycle-guarded), `walk` (applies the loaded sheet at the import's place under
the import's media), `sheet_of` / `sheet_text_and_base` (as written, with the
base URL), `document_style_sheets`, and the `styleSheet` / `ownerRule` /
`parentStyleSheet` getters. `src/css/DocumentStyles.cpp` — `load_stylesheet_text`,
`load_import_text`, `document_base`. `src/js/DomHtmlBindings.cpp` —
`link.sheet` through `link_style_sheet`.
