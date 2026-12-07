# Phase 857 — a sheet's `media` list

Task: `docs/tasks/853-a-sheets-media-list-is-missing.md` — the sheet object
had no `media` property at all, so `String(sheet.media && sheet.media.mediaText)`
read `undefined` where the two references answer a `MediaList`; Phase 853's
rule-list differential found 200 answers of that shape, one per case. Agent
Bittern. Finding 857 records what the measurement turned up: the list and the
attribute are decoupled, and the engine's three crude print filters were three
opinions where the standard wants one evaluator.

## 1. What was wrong

Every stylesheet has a `media` attribute (CSSOM §6.4.1) and it is always
there: a `MediaList` whose `mediaText` is `''` for a `<style>` written without
the attribute. The engine's sheet object carried nothing — no property, no
list — and, worse, a sheet whose `media` attribute named a query that does not
match (`media="print"`) was not a sheet at all: the element filters dropped it
from `document.styleSheets` and from the object model outright, so
`document.styleSheets[0]` was `undefined` on such a page.

## 2. The change

- **`src/js/DomStyleBindings.cpp`**: `ParsedSheet` carries `media_text` — the
  text the sheet's own list holds, set once from the element's `media`
  attribute when the sheet is created and then the list's to write.
  `MediaListState` answers for the sheet's list when `rule` is null:
  `mediaText` (get and set), `length`, `item`, `appendMedium` (deduping,
  joined with `", "`), `deleteMedium` (`NotFoundError` for a medium the list
  does not hold), and the stringifier (`String(sheet.media)` is the text). The
  list object is cached per sheet, so holding `sheet.media` twice holds the
  same list. `sheet.media` is a getter on `CSSStyleSheet`.
  `construct_style_sheet` reads the `{media: …}` init option (a string or a
  `MediaList`-like object); the default is `''` — what both references answer
  for `new CSSStyleSheet()`, not the `'screen'` the draft's older wording
  suggests.
- **`src/js/DomWindowBindings.cpp`, `src/js/DomBindings.cpp`,
  `include/litebird/js/DomBindings.hpp`**: `evaluate_media_query` moved out of
  the window bindings to the one place every reader shares — `matchMedia`, the
  `@media` rules inside a sheet, and now the sheet's own list. Three crude
  filters (`ascii_lower(...).find("print")`) had been the applied-decision in
  three places, each a different opinion of the same question.
- **The cascade**: `style_elements_of` keeps every `<style>` and stylesheet
  `<link>` element — a sheet whose media query does not match is still a
  sheet — and the collect loop in `compute_block` skips a sheet when its
  `media_text` does not match, through the shared evaluator. Sheets the
  cascade skips answer `cssRules`, `insertRule` and their `media` list.
  `document.styleSheets` lists every `<style>` sheet, matching or not.

## 3. What the references measured

Every answer in the suite's header block was taken from jsdom 31.0.0 and
Chromium 158.0.0 through the differential's own probes (one page per shape:
no attribute, `media="print"`, `new CSSStyleSheet()` with and without the
`media` option), and the two references agreed on all of them. The corpus
grows the questions: six reads on the sheet's list, two on a constructed
sheet's, and three writes — `mediaText = 'print'`, `appendMedium('screen')`,
`deleteMedium('print')` — each probing the list afterwards, the element's
attribute, and, for the set, the computed colour of the element the sheet
styles, which is how the write's re-evaluation of the cascade is asked. The
corpus also draws sheets that carry a `media` attribute (`media-sheet`
group), so the with-attribute half is asked on every case that draws one.

## 4. The ledger

The 200 `sheet:sheets:media` debts are paid: `make diff-rules` runs 7,731
graded answers with 908 disagreements, every one a pre-existing cause of the
other rows, and the ledger exact. The mutation control reports 193 cases
perturbed, 180 answers moved, and nothing else.

## 5. The suite

`tests/suites/857-a-sheets-media-list-is-missing.cpp` pins the object (its
identity, the stringifier, the empty `mediaText`, the alternatives, the
undefined named access and the `undefined`-vs-`null` indexed access),
`appendMedium`'s dedupe and join, `deleteMedium`'s refusal, the
attribute-untouched write, the cascade following the list in both directions
on a sheet that started applied and on one that started not applying, the
constructed sheet's `''` default and `{media: 'print'}`, and the `@media`
rule's own list answering as it did in Phase 853.
