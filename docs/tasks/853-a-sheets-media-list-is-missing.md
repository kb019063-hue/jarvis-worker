# A sheet's `media` list is missing

**A sheet's `media` list is missing** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. Nothing is fixed yet.

Every stylesheet has a `media` attribute and it is always there: a `MediaList` whose
`mediaText` is `''` for a `<style>` written without a `media` attribute (CSSOM §6.4.1). jsdom
31.0.0 and Chromium 158.0.0 both give one; this engine's sheet has no `media` property at all, so
`String(sheet.media && sheet.media.mediaText)` reads `undefined`. Phase 853's rule-list differential
found 200 answers of this shape — one per case, because the question does not depend on the sheet.

**Still open:** The property on the sheet object, its `mediaText` for a `<style>` with and without a `media`
attribute, `sheet.media.mediaText = '…'` (which CSSOM makes settable and which re-evaluates the
cascade), and `MediaList` itself — the string index, `length`, `item()`, `appendMedium` and
`deleteMedium`, which this campaign has not asked of any reference. The `media` attribute of a
`<style>` element is the second half: today the corpus only writes sheets without one.

## Files

`src/js/DomStyleBindings.cpp` (the sheet object), `src/css/StyleSheet.hpp`, `tools/computed/rules.py`

## Described in

CSSOM §6.4.1 (the `media` attribute), CSSOM §4.2 (`MediaList`),
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 1)

## Note

The same list is what `matchMedia()` hands back, so a fix here is the object Phase 806's lane
would meet from the other side if it ever asked a query of a sheet.
