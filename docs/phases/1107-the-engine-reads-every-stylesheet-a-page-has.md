# Phase 1107 — The engine reads every stylesheet a page has

- **Finding:** [1107 — A count of sheets was never the bound a page needed](../findings/1107-a-count-of-sheets-was-never-the-bound.md)
- **Task:** [The engine reads at most 256 stylesheets](../tasks/990-the-engine-reads-at-most-256-stylesheets.md), row 125
- **Suite:** `tests/suites/1107-a-page-reads-every-stylesheet-it-has.cpp`
- **Pull request:** `#1107`
- **Date:** 2026-12-13

## What was wrong

`DocumentStyles::build_resolver` walked the document with a counter:

```cpp
static constexpr std::size_t kMaxTotalSheets = 256;
for_each_descendant(doc, [&](const Node& node) {
    if (sheet_count >= kMaxTotalSheets) return false;   // stop the walk
    ...
```

and the adopted sheets after the document's own were cut by the same number.
The constant had stood since Phase 36 and no test or document named it, so
what it cost only showed on a page big enough to reach it: a page with 300
`<style>` elements — one rule each, `#h0 {height:50px}` to `#h299
{height:50px}` over `div {height:20px}` — gave every `div` a height of 50px in
Chromium 158.0.8127.0 and the first 255 of them here; the 256th and those
after it were 20px, in `getComputedStyle` as in the layout.

It mattered to a page that tries a phase: the landing session's pages of 10
and 11 December put one `<style>` element a case, so every case after the
255th had no rule in either cascade. 341 of the 596 lines #990 left wrong on
that page were those cases, and were as wrong on `main`.

The script-facing cascade never had a count at all — `sheet_of` and
`style_elements_of` (`src/js/DomStyleBindings.cpp`) read every `<style>` of the
tree — which is why the two cascades agreed here instead of disagreeing: the
layout and `getComputedStyle` were fed by two different readers of the same
page, and only one of them had the cap.

## What changed

`src/css/DocumentStyles.cpp` only. The count of 256 becomes a count far above
any document — `kMaxCascadeSheets = 2^20` — so that it is no longer a bound a
real page can meet, and the cascade reads every sheet a document has.

A byte budget was tried first, and it was wrong: `kMaxStylesheetBytesPerDocument`
= 8 MiB summed over the document. Junco's trial of that head (2 LOST of 8)
found the case it breaks — a document whose *first* sheet is an 8 MiB comment
and whose second sheet is one small rule: the comment spent the budget, the
rule was dropped, and the `width: 77px` it sets was not applied where `main`
and Chromium both apply it. A bound summed over a document lets one huge sheet
starve every sheet after it, which the count of 256 never did. Bytes are the
cost of *fetching*, and an inline `<style>`'s text is already in the document's
memory before any CSS is parsed; the fetch is already bounded by
`StyleSheetCache::kMaxExternalFetches` (128) and by the loader's own response
sizes. So the count goes away as a practical bound and nothing new takes its
place.

That trade is deliberate and is the finding's: the two things the old constant
did — stop a hostile document and stop a large page — are not the same job,
and a count of elements did neither well. A page with 100,000 tiny `<style>`
elements (2.9 MB of markup) parses and lays out in 0.36 s here, at the same
time as the 300-sheet page.

## Verification

The suite's page is 300 sheets and 300 `div`s, and asks four things:

- `getComputedStyle` heights of `#h254` (the last sheet the old counter read),
  `#h255`, `#h256` (the first it did not) and `#h299` — all `50px`, where
  `#h256` and `#h299` were `20px` before;
- the same two boxes through `getBoundingClientRect().height` — `50`, so the
  layout is held to it as well as the script;
- `document.styleSheets.length` — 301 (the page's own `div` sheet and 300), and
  `document.styleSheets[300].cssRules.length` — 1, since the object model must
  not stop where the cascade did.

Measured on `build/litebird` at this head against the same binary on `main`
`57654dc`:

- `make -j2 test` — **1001** suites, all passed (the new one included);
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make wpt` 9570/9824 with 0 unlisted,
  `make render-conformance` 77/78 with the one recorded, plus 41/41 and canvas
  45016/45016 — every score unchanged;
- the page read by hand through `--run-script` against `main`'s own binary
  (`/tmp/mainwt`, built at `57654dc`) and this head: `50px 50px 50px 20px 20px
  20px` for the boxes 0, 199, 254, 255, 256, 299 before, and six times `50px`
  after — the suite's own claim, measured where it was first seen;
- paired test262 over the default directories (15,686 tests):
  `run_test262.py --binary before=/tmp/mainwt/build/litebird --binary
  now=build/litebird` — **15453 → 15453, 0 gained, 0 lost**;
- a page of 3,000 `<style>` elements lays out in 0.45 s here, so the count was
  never what kept a page fast;
- a document 9 MiB of CSS, in 3,145 sheets, is still stopped at the bound: the
  sheet after it styles nothing (`rgb(7, 7, 7)` on `#last` is not applied).

## Still open

Nothing in the study of this row. The engine now reads the CSS a page sends up
to 8 MiB of it, in however many elements it comes. A layout that wants a
smaller bound of its own for one tree is a separate question, and Chromium has
none.
