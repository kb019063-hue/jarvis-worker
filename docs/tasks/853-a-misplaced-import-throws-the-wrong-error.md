# A misplaced `@import` throws the wrong error

**Narrowed in Phase 1538** ([phase](../phases/1538-an-import-s-layer-and-supports-reach-the-cascade.md), [finding](../findings/1538-an-import-s-prelude-was-read-as-its-media-list.md)): the `layer()` and `supports()` of an import are read and applied. The `@namespace` insertion this row also named already matches Chromium 158, which throws `InvalidStateError` and not `HierarchyRequestError`, on all six probes.

**A misplaced `@import` throws the wrong error** since Phase 853 ([phase](docs/phases/853-a-stylesheet-s-rule-list-inserted-and-deleted.md),
[finding](docs/findings/853-what-a-stylesheet-s-rule-list-is.md)): Phase 853 built the rule-list
differential — a `<style>` sheet's `cssRules`, each rule's `cssText`, `selectorText`, `style`, `type`,
index and parent, one write through `insertRule`/`deleteRule` and what it returned, and nine rules a
sheet cannot take and the error each threw — asked of this engine, jsdom 31.0.0 and Chromium 158.0.0
and graded only where the two references agree. They agreed on all 6,370 answers and this is one of
the six causes behind the 1,119 that disagree. **Done in Phase 928**: checked on main at ffb8c8f1, a misplaced `@import` throws `HierarchyRequestError`, as both references do (`insertRule` at the end of a sheet with rules is refused; `insertRule` at index 0 is accepted). Phase 1716 is that check, written down: the row was still open in the table.

`insertRule('@import "x.css";', sheet.cssRules.length)` — an `@import` after other rules — throws
in all three implementations, and all three are right to refuse it. But refusing it is not a syntax
error: the rule parses, and CSSOM §6.4.2 says the insertion is refused with a
**`HierarchyRequestError`** because an `@import` may only precede the other rules. Both references
throw that; this engine throws `SyntaxError`, so a page that catches one name and not the other —
`e.name === 'HierarchyRequestError'` is the documented way to tell "wrong place" from "not a rule" —
takes the wrong branch here. 200 answers.

Phase 928 recognizes a conservative set of import URL tokens and reports
`HierarchyRequestError` when those are inserted after an existing rule in an
ordinary stylesheet, or inside a media rule. It preserves `IndexSizeError`
precedence, malformed-rule `SyntaxError`, and the constructed-sheet rejection.
The measured rule-list ledger falls from 200 to zero; see
[phase 928](docs/phases/928-misplaced-css-import-errors.md).

**Still open:** ~~Valid imports inserted at a legal position are still refused:
this engine has neither a CSSImportRule object nor stylesheet import loading.~~
**Phase 1179 loads them**: an `@import` in a `<style>` or a `<link>` reaches
`getComputedStyle`, `CSSImportRule.styleSheet` is the sheet it loaded (with
`href`, `ownerRule`, `parentStyleSheet` and a live rule list — an `insertRule`
through it is an edit of the cascade), `document.styleSheets` lists the linked
sheets, and `link.sheet` answers. 62 measured lines: `main` wrong on 36, the
head on 1 (a failed import's sheet is opaque in the browser and this engine has
no origin check), **mended 35, LOST 0**. What that leaves:

- **`insertRule` refuses a valid import whose quoted URL holds a brace**: `insertRule(
  '@import url("data:text/css,p{color:red}");', 0)` throws `SyntaxError` where Chromium 158
  inserts it. Found in Phase 1538 and not fixed there: the brace check in
  `parse_inserted_rule` does not hold to the quotes of the prelude. Measured on the engine of
  Phase 1538; the same URL without braces inserts.
- **The subset parser** still excludes EOF-closed strings, URL functions,
  complex CSS escapes, an unquoted `url()` holding a brace, and other valid
  forms; their error and behaviour still need full CSS Syntax parsing.
- ~~**An import carrying `layer()` or `supports()`** (CSS Cascading 5 §4.1) is
  read as the URL and the media list alone: the rest of the prelude is dropped,
  so the imported sheet stands in the importing sheet's own layer.~~
  **Phase 1538 reads them**: `layer`, `layer(name)` and `supports(...)` are read
  before the media list, in the order the grammar gives, and the cascade and
  `getComputedStyle` put the sheet in its layer and drop it when the condition
  fails; `CSSImportRule.layerName` and `supportsText` answer. See
  [phase 1538](docs/phases/1538-an-import-s-layer-and-supports-reach-the-cascade.md).
- **`@import` ordering against an inserted `@namespace`** is decided by the
  rules' places (Phase 947, Phase 1121), and no longer wants anything the
  import rule itself lacks.
- Namespace insertion and its `InvalidStateError` are unimplemented CSSOM
  behaviour, still separate.

## Files

`src/js/DomStyleBindings.cpp` (`insertRule`'s refusals)

## Described in

CSSOM §6.4.2 (`insertRule` and the errors it throws), CSS Syntax 3 §5.4,
`docs/findings/853-what-a-stylesheet-s-rule-list-is.md` (cause 3)

## Note

The engine's `@import` handling for a `<style>` element is separate and already refuses a
misplaced one; the question here is which error the *script* path reports.

**Done in Phase 1609** ([phase](../phases/1609-insertrule-quoted-brace-import.md), [finding](../findings/1609-a-brace-in-a-quoted-url-was-read-as-a-block.md)): the braced quoted URL of an inserted `@import` is read as a statement, and the first bullet above is closed. The subset parser and the namespace insertion are still open.
