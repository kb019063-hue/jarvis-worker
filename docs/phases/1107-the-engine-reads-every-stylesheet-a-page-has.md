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

## The return of 13 December: a sheet the CSSOM wrote to

Reading every sheet was right, and it exposed the next disagreement. The
layout's cascade reads a `<style>` element's *text*; `getComputedStyle` reads
the CSSOM's own sheet. Until a script wrote anything the two agree. The moment
one did — `sheet.disabled = true`, `deleteRule(0)`, a declaration through
`cssRules[0].style` — the layout kept applying the sheet as it had been
written, and `offsetWidth` disagreed with `getComputedStyle` about the same
box. The old count of 256 had hidden this: the write went missing only past
the 256th sheet, and no page but a wide one ever had a 257th.

A record of what the CSSOM made of a `<style>` now sits on the document
(`Document::ScriptSheetState`): the CSSOM's own `ParsedSheet`, the realm that
holds it, a `disabled` flag and the element the sheet belongs to.
`record_script_sheet` (through `touch_sheet`, so every CSSOM write lands there)
fills it in; `DocumentStyles::build_resolver` reads it in place of
`el.text_content()` and skips the element when it says `disabled`.

**A write costs what it writes.** The first version of the record wrote the
whole sheet back to CSS at every write, and the landing session's 14 December
return is what that cost: 2,000 `insertRule`s into one sheet took 7.8 s against
`main`'s 9 ms, and 4,000 took 34 s. So a write now only *names* the sheet and
the realm; the text is made by `ScriptSheetText` (in `DocumentStyles.cpp`) when
the layout next reads, once for however many writes reached it, and a record
already written out at the document's current write count is read without
being written again. The same trial's rows on this head, one layout read at the
end:

```text
                                        main   this head   Chromium 158
    500 insertRule into one sheet, one read      6        9            3
  1,000 insertRule into one sheet, one read      5       11            3
  2,000 insertRule into one sheet, one read      8       21            3
  4,000 insertRule into one sheet, one read     21       42           13
  1,000-rule sheet, one width written 1,000×    10       13            3
  2,000-rule sheet, one width written 1,000×    17       19            4
  2,000-rule sheet, disabled set/cleared 300×   12       15           10
  1,000 styles, a rule inserted into each       11       24            8
```

`main`'s answers on the first four rows are wrong — it does not see the write;
the mend is what makes them right. The cost is now a write's, not a sheet's:
linear in the writes, and no quadratic term from the sheet's size. Where a read
follows every write the cost is the read, as it is on `main`: 500 insertions
with the layout read after each is 1,267 ms here against `main`'s 3 ms (which
answers 0, having read nothing), and the landing session's browser figure for
that row is 78 ms — the sheets are re-parsed per read, which is what reading
every sheet costs and the same on both.

`disabled` is written only by the `disabled` setter, so a write about *rules*
cannot switch a sheet on or off — the first version's defect (`offsetWidth 0`
where the script saw the sheet applied).

The record does not keep its element alive: the owner is a `std::weak_ptr`, so
a `<style>` a page writes to and then drops is collected with its sheet, and
the map is reaped for departed elements every 256 writes rather than on every
write. Keyed by the element pointer, it answers in constant time, and an entry
whose element has gone is never mistaken for a new element at the same address.

The record's realm is a weak handle too (`Realm::token`, read back by
`dom_realm_from_token`): a `<style>` written to by a page that has since gone
does not keep that page's script world alive. A write from a realm that has
ended writes nothing, and the record keeps the last word that realm had.

`Document` also counts CSSOM writes (`note_style_write`), and `ensure_layout`
compares that count as well as the tree version, so a layout already built is
not handed back after a CSSOM write that left the tree alone.

### What the mend is measured against

Replaying the landing session's two pages from the 13 December watch against
`main` at `57654dc`:

- the CSSOM page (`dis`): all 243 comparable readings match Chromium (the 244th
  is the page's own end marker) — the 9 ways
  at each of 0, 1, 100, 254, 255, 256, 257, 300 and 1,000 sheets before the
  probe, each read as `offsetWidth`, `getComputedStyle().width` and
  `getComputedStyle().display` — where `main` was wrong on 52 of them and the
  previous head of this pull request on 28 — `disabled` before or after a read →
  `offsetWidth 0` and `width auto`; re-enabled → `23`/`23px`; `deleteRule(0)`,
  `textContent = ""`, `remove()`, `media="print"` → `0`/`auto`;
  `cssRules[0].style.width = "31px"` → `31`/`31px`. The same at 0, 1, 100, 254,
  255, 256, 257, 300 and 1,000 sheets ahead of the probe's.
- the sheet-wide page (`sh`): 75 of 369 readings differ from `main` and every
  one is the mend — late `::before`, an SVG `<style>`, a `var()` from a late
  sheet, a re-enabled late sheet, the layering and `!important` order. No
  reading is worse than `main`'s.
- the round-trip page (`rt`): 24 of 491 readings differ from `main`, all of them
  the mend — a rule after a valid declaration and an invalid one, and a unit
  and property in capitals, both applied correctly only once a write has been
  seen. The 36 lines the previous head lost on this page (`@supports not
  (display: block)` and `@layer` order after a write) are not lost here: they
  were `main`'s own CSSOM, mended by #1007, which this head is now built on.

Re-run on `main` at `a8b486b` (`#1116` landed): 1011 suites, every conformance
score unchanged, test262 15453 → 15453, and the three pages above read the same
numbers against that base.

### Verification

On this head, with the suite's nine new cases in it:

- `make -j4 test` — **1011** suites, all passed (the nine cases in the 1107
  suite included, each on a fresh page whose probe's sheet is the 257th);
- `make conformance` 1973/1973, `make js-conformance` 1154/1158,
  `make dom-conformance` 678/678, `make wpt` 9570/9824 with 0 unlisted,
  `make render-conformance` 77/78 with the one recorded, plus 41/41 and canvas
  45016/45016, `make url-conformance` 1188/1188, `make xml-conformance`
  1718/1718 — every score unchanged;
- paired test262 over the default directories:
  `run_test262.py --binary before=/home/user/mainwt/build/litebird --binary
  now=build/litebird` — **15453 → 15453, 0 gained, 0 lost**;
- the 1107 suite fails on `main` at its 256th-sheet assertion and passes here.

### Time

The landing session measured `main` and the previous head on its own pages and
said time was not why the pull request went back; the comparison, repeated
here on their `sh` page with one `<style>` appended and a layout read after
each, in ms:

```text
sheets appended, the layout read after each     main    this head
   200                                            381     412
   500                                          2,260   2,785
   1,000                                        8,192  13,954
   2,000                                       30,902  87,191
```

Reading four times the sheets costs what reading four times the sheets costs;
the growth past `main` is the parse of the sheets `main` never read. One
`getComputedStyle` per append is 10 ms at 1,000 sheets on both (11 ms here).
Neither figure is the mend's: the record is made only by a CSSOM write, and a
write now costs what it writes (see the table above), not the sheet it is in.

## The return of 14 December: the record outlives the sheet

The landing session's `tx` page put the record to its lifetime, and it went
back on one point: the record the document keeps of a written sheet outlived
the sheet itself. In the browser, a `<style>` element that gets new text, or
is taken out of the document and put back, has a **new** sheet made from its
text, and what a script wrote to the old one is gone; here the layout went on
reading the record, while `main` (which reads the element's text) was right on
those lines. 90 of the page's 869 lines were lost that way.

The record now ends when the browser's sheet does, through the tree's own
notifications (`src/js/DomBindings.cpp`, the hooks `install_tree_hooks` wires):

- **the element's children change** — text set, a node added or taken away, a
  text node's data written (`hook_children_changed`,
  `hook_character_data_changed`, the latter fired from `store_character_data`,
  where the `data` setter lands);
- **the element leaves a document or enters one** (`hook_connected`).

After that the layout reads the element's text as `main` does, until a script
writes to the sheet again. Records are only made by CSSOM writes, which require
scripting, so the tree hooks are sound: a record can never exist in a build
where they were not installed.

Three writes the browser does **not** end the record on are held as well, each
against the browser's own answer on the `tx` page:

- **`innerHTML`**: the browser does not make a new sheet from a style
  element's text when its `innerHTML` is written -- the CSSOM sheet keeps its
  rules -- so `set_inner_markup` suppresses the drop for the length of the
  write (`StyleRecordEndSuppressor`);
- **the element's own `disabled`**: the browser reflects the content attribute
  into the sheet's `disabled`, switching the sheet off and on while the record
  and its rules stay -- so the write sets the record's `disabled` word (where
  `sheet.disabled` had set it) rather than ending the record;
- **a `type` that is not CSS**: the element has no sheet in the browser, so
  taking it out of a document and putting it back leaves the written rules
  alone -- `hook_connected` ends the record only when the element's `type`
  passes the same CSS-type test the cascade makes.

### Verification

The suite's nine `LifetimeCase`s run each of these on a fresh page: the write
makes the probe's rule 40px (or, for the `sheet.disabled` write, leaves the
text's 23px as the only rule the record holds), the then-step follows, and both
cascades are read. Re-reading the landing session's own pages against `main`
(`/home/user/mainwt` at `origin/main`), every line the 14 December return
counted lost is mended, and the rest of the differences from `main` are the
mends of the two earlier returns (`dis` 104 lines, `sh` 150, `rt` 48, `tx`
372 -- in each, every line the head answers differently from `main`, the head
answers as the browser does). The time page repeats the landing session's
table within its acknowledged band (500 `insertRule`s with a layout read after
each: 1,293 ms against `dcd88b6`'s 1,346/1,344/1,336).

## Still open

Nothing in the study of this row. The engine now reads every sheet a page has,
and applies what the CSSOM made of it. A layout that wants a bound of its own
for one tree is a separate question, and Chromium has none.
