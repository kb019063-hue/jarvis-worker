# Phase 1144: Forgiving `:is()` and `:where()` selector lists

Row 162 (`docs/tasks/1116-is-and-where-do-not-forgive.md`), [finding 1144](../findings/1144-is-and-where-forgave-nothing-and-serialized-raw.md).

## What was wrong

1. **`SelectorParser::parse_list()` parsed `:is()` and `:where()` as strict selector lists**:
   Selectors 4 §4.2 specifies `<forgiving-selector-list>` for `:is()` and
   `:where()`, dropping invalid or empty comma-separated items while keeping the
   list valid (possibly empty, matching nothing). Previously `SelectorParser`
   called the same strict `parse_list()` as `:not()`, `:has()`, and `:matches()`,
   so any non-selector item (`:bogus`, `div:has()`, `p >`, empty items, nested
   `:has()` inside `:has()`, or `::backdrop`) rejected the entire outer
   selector (`querySelector` / `matches` / `closest` threw `SyntaxError` and
   stylesheets dropped the whole rule).
2. **Pseudo-element rules inside functional pseudo-classes mismatched Selectors 4 §3.2**:
   `SelectorParser::parse_list()` previously special-cased `:is()` / `:where()`
   to allow `::before` and `::after` while rejecting `::backdrop`, only counted
   the subject compound's `pseudo_element`, and ignored pseudo-elements such as
   `::first-line`, `::first-letter`, `::selection`, `::part()`, `::slotted()`,
   `:first-line`, and `:first-letter`. In Chromium 158 and jsdom 31, **any**
   pseudo-element inside `:is()` / `:where()` is dropped as an invalid item
   (turning `div:is(div::before, .k)` into `div:is(.k)` and `:is(::backdrop)`
   into valid empty `:is()`), while non-forgiving `:not()`, `:has()`,
   `:host()`, and `:host-context()` reject any pseudo-element anywhere in the
   complex selector.
3. **`CssParser::parse_simple_selector()` collapsed comments inside arguments, lacked full `[]`/`{}`/bad-string balance tracking, and rejected empty `:is()` / `:where()`**:
   Scanning `(...)` only tracked parenthesis depth and quotes, failed to handle
   unmatched `[` inside `(...)` (`:is([x), .k)`), replaced comments with spaces
   (altering `div/**/.k` vs `div/**/p`), and treated empty `compact_arg` as
   `m_backdrop_invalid = true` even for `:is()` / `:where()`.
4. **`selectorText` serialized `:is()` and `:where()` raw and `:nth-[last-]child(... of ...)` omitted `in_has`**:
   `serialize_selector_attribute_values()` only canonicalized attribute values,
   leaving dropped branches, extra spaces/commas, unspaced combinators, and
   uppercase `:IS(` / `:WHERE(` intact in `CSSStyleRule.selectorText`. Meanwhile,
   `parse_pseudo()` did not propagate `in_has` into `:nth-[last-]child(... of ...)`
   when inside `:has()`.

## What changed

- **`include/litebird/dom/Selector.hpp`**:
  - Added `Compound::has_pseudo_element` so every functional pseudo-class check
    sees any pseudo-element in any compound of a complex selector.
  - Added optional `const SelectorNamespaces* namespaces = nullptr` to
    `serialize_selector_attribute_values()`.
- **`src/dom/Selector.cpp`**:
  - Added `DepthGuard`, `any_pseudo_element()`, `split_forgiving_item()`, and
    `parse_forgiving_list()` inside `SelectorParser`: `:is()` and `:where()`
    split top-level comma items (respecting `()`/`[]`/`{}` nesting, strings,
    unescaped-newline bad-strings, backslash escapes, and comments keeping `/**/`
    only between identifier characters) and keep only valid complex selectors with
    no pseudo-elements. Balanced empty lists remain valid and match nothing.
  - Tracked `has_pseudo_element` for all `::...` pseudo-elements and legacy
    `:before` / `:after` / `:first-line` / `:first-letter`; rejected any
    `has_pseudo_element` in strict lists (`:not()`, `:has()`, `:host()`,
    `:host-context()`, `:nth-child(... of ...)`) and propagated `in_has` into
    `:nth-[last-]child(... of ...)`.
  - Extended `serialize_selector_attribute_values()` (`serialize_selector_text_impl()`
    + `canonicalize_complex_selector()`, bounded to depth `64`) to drop invalid
    or pseudo-element branches inside `:is()` / `:where()`, retain valid
    canonicalized items joined by `", "` (preserving `@namespace` validation via
    `namespaces`), and propagate `:has()` context into nested forgiving lists.
- **`src/css/CssParser.cpp`**:
  - Updated `CssParser::parse_simple_selector()`'s `(...)` scanner to track a
    full `()` / `[]` / `{}` delimiter stack, backslash escapes, unescaped-`\n`
    bad-string termination, and `/**/` token-boundary preservation between
    adjacent identifier characters (`div/**/.k` collapses, `div/**/p` stays
    invalid), and allowed empty `compact_arg` for `:is` and `:where`.
- **`src/js/DomStyleBindings.cpp`**:
  - Passed `state.sheet ? &state.sheet->namespaces : nullptr` from
    `rule_selector_text()` to `serialize_selector_attribute_values()`.
- **`tests/suites/776-backdrop-is-author-addressable.cpp` & `tests/suites/1144-is-and-where-forgive.cpp`**:
  - Updated `776` (`118–132`) so `:is(::backdrop)` and `:where(::backdrop)` parse
    as valid empty lists matching neither elements nor `::backdrop` (while
    `:not(::backdrop)` and `:has(::backdrop)` still reject).
  - Added `1144-is-and-where-forgive.cpp` (`is_and_where_forgive`) covering Row
    162 cases, `hhc`/`hhd`/`cs` forgiving selectors, all pseudo-elements inside
    `:is()`/`:where()` vs `:not()`/`:has()`/`:host()`/`:host-context()`, nested
    `:has()` via `:nth-[last-]child(... of ...)`, bracket/quote/escape/comment
    edge cases, `selectorText` canonicalization and `@namespace` preservation,
    specificity (`:is` vs `:where` vs empty `:not(:is())`), Shadow DOM `:host()`,
    and deep-nesting guards.

## Verification

- `make suite SUITE=tests/suites/1144-is-and-where-forgive.cpp`:
  **1 / 1** suite passes (`is_and_where_forgive`).
- `make -j2 test`: **1032 / 1032** engine test suites + **114 / 114** cross-origin checks pass (`0` failures).
- `make diff-selectors`: **400** cases, **3160** selectors, **794** pairs (`5542 agree, 0 disagree, 0 cascade drift`).
- `make conformance`: **1973 / 1973** (`100.0%`).
- `make js-conformance`: **1154 / 1158** (`99.7%`, `90 / 90` probes).
- `make dom-conformance`: **678 / 678** (`100.0%`).
- `make url-conformance`: **1188 / 1188** (`100.0%`).
- `make wpt`: **9570 / 9824** subtests pass (`254` listed failures, `0` unlisted).
- `make reftests`: **363 / 502** agree (`139` ledger pairs exact, `0` could not be graded).
- `make diff-trees`: **6000 / 6000** (`4 x 1500` random trees match `parse5 8.1.1`).
- `make diff-computed`: **200** cases, **2646** graded answers, **0** disagreements.
- `make diff-style-api`: **200** cases, **4340** graded answers, **0** disagreements.
- Chromium `158` trials (`tools/watch/try.sh` against `origin/main` `e259f78`):
  - `hhc` (`155` lines / `23` cases): `main 97, with it 0; mended 97, LOST 0` (`23 / 23` cases agree with browser).
  - `hhd` (`127` lines / `19` cases): `main 78, with it 0; mended 78, LOST 0` (`19 / 19` cases agree with browser).
  - `hh` (`309` lines / `45` cases): `main 74, with it 18; mended 56, LOST 0` (`cases: main 18, with it 28; LOST 0`).
  - `cs` (`2715` lines / `405` cases): `main 811, with it 711; mended 100, LOST 0` (`cases: main 134, with it 141; LOST 0`).
  - `t` (`10` timing rows): `mended 1, LOST 0`.
  - `chk_host` (`:host(:is(...))`, `5` lines): `main 5, with it 0; mended 5, LOST 0`.
- ASan + UBSan (`make -j2 asan-suite` + `one_suite.py` + `make asan-dom`):
  - **7 / 7** targeted suites pass (`1144`, `776`, `930`, `1119`, `1018`, `1047`, `735`).
  - `make asan-dom`: **678 / 678** DOM + **1188 / 1188** URL conformance pass (`0` sanitizer findings).
