# A sheet's `media` list is missing

**Done in Phase 857** ([phase](docs/phases/857-a-sheets-media-list-is-missing.md),
[finding](docs/findings/857-the-list-and-the-attribute-are-decoupled.md)): the sheet's `media`
property is a `MediaList` — the same object every read, `mediaText` `''` for a `<style>` without
the attribute and the attribute's text for one with it, `length`/`item` over the comma-separated
alternatives, `appendMedium` (deduping, joined with `, `), `deleteMedium` (`NotFoundError` for a
medium the list does not hold), the stringifier (`String(sheet.media)` is the text), and no named
access (`media['print']` is `undefined`; the indices are the only names). The list is set once from
the element's attribute at the sheet's creation and is then the list's to write: a `mediaText` write
re-evaluates the cascade and does not touch the attribute, and the cascade reads the list — both
measured, agreeing, in both references. `new CSSStyleSheet()` carries `''` (not `'screen'`), and the
`{media: '…'}` init option is read. A sheet whose media query does not match is now in the object
model — it was filtered out of `document.styleSheets` outright before — and only the cascade skips
it, through the one evaluator `matchMedia` answers with. The corpus writes sheets with and without
a `media` attribute; `sheet:sheets:media`'s 200 ledgered answers are paid (the lane is 7,731 graded
answers, 908 debts, ledger exact). `tests/suites/857-a-sheets-media-list-is-missing.cpp` pins all of
it. Still open beside the row: a `<link rel=stylesheet>` element is not in `document.styleSheets`
(the cascade reads it; the object model does not list it — pre-existing, unmeasured), and whether
the references follow a *later* change to the element's `media` attribute after the sheet exists
was not asked, so nothing is claimed there.

## Files

`src/js/DomStyleBindings.cpp` (the sheet object), `src/css/StyleSheet.hpp`, `tools/computed/rules.py`

## Described in

CSSOM §6.4.1 (the `media` attribute), CSSOM §4.2 (`MediaList`),
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 1)

## Note

The same list is what `matchMedia()` hands back, so a fix here is the object Phase 806's lane
would meet from the other side if it ever asked a query of a sheet.
