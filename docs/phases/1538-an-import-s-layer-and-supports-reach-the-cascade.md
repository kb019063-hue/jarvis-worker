# An `@import`'s `layer` and `supports()` reach the cascade

**Phase 1538** reads the `layer` and the `supports(...)` of an `@import` before its media list,
in the order CSS Cascading 5 §4.1 gives them, and applies them. The imported sheet stands in
its layer, and it stands in the cascade only while the `supports()` condition holds. Until
this phase the whole tail after the URL was the media query, so such an import loaded nothing
that applied. Finding 1538 says why.

This phase is row 16 of the board (`docs/tasks/853-a-misplaced-import-throws-the-wrong-error.md`),
narrowed to this one open item. The rest of the row's open list is not in it: the subset parser's
coverage of valid `@import` forms (EOF-closed strings, URL functions, complex escapes) is still
open, and so is the ordering of an import against an inserted `@namespace`, which the row
already calls decided. The `@namespace` insertion error the row also named already matches
Chromium 158 (`InvalidStateError`, on all six probes), so it needed no change.

What changed:

- `include/litebird/css/CssParser.hpp`, `src/css/CssParser.cpp`: `CssParser::ImportConditions`
  and `parse_import_conditions`, which reads `layer`, `layer(name)`, `supports(...)` and the
  media list in that order (a `layer` after a `supports(...)` is media, as Chromium reads it),
  with comments removed first (a `layer()` with no name is media, as Chromium reads it), and
  `import_supports_condition`, which makes a declaration
  `prop: value` into `(prop: value)`, and leaves a condition (`not (...)`, `(...)`,
  `selector(...)`, `font-tech(...)`) as written.
- `src/css/DocumentStyles.cpp`, the collector that builds the sheet the layout and the painting
  read: an import whose `supports()` does not hold loads nothing, and a loaded sheet of a
  `layer` is wrapped in `@layer name { }`, or `@layer { }` for the bare keyword.
- `src/js/DomStyleBindings.cpp`: the import rule keeps the layer, the support text and the
  condition (`supports_text`, the answer the cascade caches); the cascade walk puts the loaded
  rules in the layer (an anonymous one for the bare keyword) and skips them when the condition
  fails; `cssText` writes `layer`, `layer(name)` and `supports(...)` back in order; and
  `CSSImportRule` answers `layerName` and `supportsText`.

## Verification

- Chromium 158.0.0 and the engine agree on every line of the phase's probe
  (`.scratch-next/import-layer/`, not committed): the nine imports of `page1.html` and the
  colours of eight elements, the layer ordering of `page2.html`, and the combined page of the
  suite, `page3.html`. The one difference is the `mediaText` of the ninth import, a `layer`
  written after `supports(...)`: Chromium keeps the media list as written (`layer(base.sub)`),
  and the engine serialises it as `not all`. The cascade is the same (the import does not apply),
  and the suite does not assert that field.
- The suite `tests/suites/1538-an-import-s-layer-and-supports-reach-the-cascade.cpp` holds the
  nine rules as CSSOM reads them, the colours of the eight elements, and the layer order to
  Chromium's strings.
- `make test` is exit 0 with 1320 `PASSED` lines and no failure, the new suite among them.
- `make reference-diff`: 36 pages agree with Chromium, 321 boxes graded, 0 disagree.
- `make render-conformance`: 41/41 pages match their reference pixels; canvas harness 45016/45016.
- `make reftests`: 502 pairs from 808 pages; 368 agree, 134 disagree, 0 ungraded. The ledger
  records 134 pairs and exactly those disagree.
- `tools/ci/check_docs.py`, `tools/ci/check_suites.py`, `make check-numbers`: each 0 failures.

## Still open

- The subset parser that reads an `@import` prelude still refuses some valid forms (EOF-closed
  strings, URL functions, complex CSS escapes, an unquoted `url()` holding a brace). Their error
  and their behaviour need the full CSS Syntax parsing; see row 16.
- `insertRule` refuses a valid `@import` whose quoted URL holds a `{` (`url("data:text/css,p{color:red}")`),
  which Chromium inserts. The brace check in `parse_inserted_rule` does not hold to the quotes; the
  same URL without braces works. It is row 16's, recorded there, and not changed in this phase.
- An import whose media list does not match is not loaded by the collector (Chromium loads it and
  applies nothing); the cascade result is the same, and the `styleSheet` it answers is not
  asserted here.
- The `mediaText` of an invalid media list after an `@import` is `not all` in the engine, and the
  text as written in Chromium (the `layer` after `supports` case above).
