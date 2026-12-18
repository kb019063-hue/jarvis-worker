# Phase 1119: Cascade drops rules whose selectors or pseudo-class arguments are invalid

Row 161 (`docs/tasks/1116-a-rule-whose-not-holds-no-selector-still-styles.md`), [finding 1119](../findings/1119-cascade-kept-and-matched-invalid-not-arguments.md).

## What was wrong

Litebird builds `sheet.cssRules` in `DomStyleBindings` using `SelectorList::parse`,
while layout-computed styles (`getComputedStyle(el).width`) query the cascade built
by `CssParser::parse` and `StyleResolver`:

1. **Invalid `:not()` and functional arguments survived `CssParser`**:
   `CssParser::parse_simple_selector` only set `m_backdrop_invalid = true` when
   `SelectorList::parse(compact_arg)` succeeded and `SelectorList::parse(":" +
   pseudo_name + "(" + compact_arg + ")")` failed (specifically `::backdrop` or
   `p::before`). Any non-selector argument — `:not()`, `:not(:bogus)`,
   `:not(:has())`, `:not(:has(p::before))`, `:not(:has(:bogus))`,
   `:not(:has(:has(span)))`, `:not(p, :bogus)`, `:not(:nth-child(bad))`,
   `:not(:lang("en"))`, `:not(:host(:has(i)))`, `:not(div#)` — left
   `compiled_arg` null and `sel.invalid` `false`, keeping the rule in
   `sheet.rules`. The same applied to invalid `:has(...)`, `:nth-child(... of ...)`,
   `:lang(...)`, `:host(...)`, unknown single/double-colon pseudo-classes/elements
   (`:bogus`, `::bogus`, `::not(p)`, `::before(x)`), bare functional names
   (`:not`, `:has`, `:is`, `:where`), unclosed `(` / `[`, empty `#` / `.`,
   malformed attribute operators (`[bad=]`, `[=a]`, `[]`), and leading/consecutive/
   dangling combinators (`> div`, `div > + p`, `div >`).
2. **`StyleResolver` matched invalid `:not()` / `:host()` arguments via a
   literal fallback and ignored `:nth-[last-]child(... of ...)`**:
   When `pc.compiled_arg` was null in `StyleResolver::matches_simple_selector`,
   `:not()` and `:host()` fell back to constructing a dummy `SimpleSelector` with
   `tag_name = arg`. For `<div id="a">` and `div:not(:bogus)`, no element had tag
   `:bogus`, so `:not(:bogus)` evaluated `true` and styled every `<div>` (`7px`
   instead of Chromium 158's `not 7px`). Meanwhile, `:nth-[last-]child(... of ...)`
   did not compile `pc.compiled_arg`, passed `"1 of p"` to `match_nth_formula`,
   and never matched; `:focus-visible`, `:dir()`, `:host-context()`, and
   `:state()` fell off the pseudo-class `if/else` chain and returned `true`.

## What changed

- **`src/css/CssParser.cpp`**:
  - In `CssParser::parse_selector()`, mark leading combinators (`sel.parts.empty()`),
    consecutive combinators (`need_comb`), and trailing combinators (`need_comb`
    at end of selector) invalid (`sel.invalid = true`).
  - In `CssParser::parse_simple_selector()`, mark empty `#` / `.`, unclosed
    `[` / `(`, unclosed quotes inside `[...]` / `(...)`, empty attribute keys/
    values (`[]`, `[=a]`, `[bad=]`), double-colon functional pseudo-class spellings
    (`::not`, `::before(x)`, `::bogus`), non-paren functional names (`:not`,
    `:has`, `:is`, `:where`, `:matches`), and argument-less single-colon pseudos
    given parentheses (`:hover(x)`) invalid via `m_backdrop_invalid = true`.
  - Validated `:has(...)`, `:not(...)`, `:is(...)`, `:where(...)`, `:matches(...)`,
    `:host(...)`, `:nth-[last-]child(... of ...)`, `:nth-[last-]of-type(... of ...)`,
    `:lang(...)`, and remaining unknown pseudo-classes/elements against
    `SelectorList::parse(...)`, compiling `pc.compiled_arg` for `:nth-child(... of ...)`
    and `:nth-last-child(... of ...)` (`":" + pseudo_name + "(" + compact_arg + ")"`,
    marking `has_dynamic_specificity = true`), and compiling `:not(...)`/`:host(...)`/
    `:is(...)`/`:where(...)`/`:matches(...)` without skipping `> 512`-byte or
    `> 16`-combinator valid arguments.
  - Preserved `CssParser::parse_rule()`'s per-selector drop behavior required by
    suite `776` (`::backdrop span, dialog::backdrop`), `tests/test_suite.cpp`'s
    non-`of` `nth-child(+ 2n + 1)` formulas, `a:visited` / `a:link` for WPT
    `css-color` reftests, and stray-`;` recovery (`p { color: red }; div { ... }`).
- **`src/css/StyleResolver.cpp`**:
  - Evaluated compiled `:nth-child(... of ...)` and `:nth-last-child(... of ...)`
    via `pc.compiled_arg->matches(*element)`.
  - Removed the dummy `SimpleSelector sub_sel` fallback from `:not()` and
    `:host()`, validating uncompiled arguments via `SelectorList::parse` so an
    invalid or unparseable `:not(...)` / `:host(...)` / `:is(...)` / `:where(...)` /
    `:matches(...)` argument matches nothing (`return false;`).
  - Checked `element->is_focused()` for `:focus-visible`, evaluated `:dir(ltr)`
    and `:dir(rtl)` by walking the element and its HTML ancestors (crossing a
    shadow boundary to the host) for the nearest `ltr`/`rtl` `dir` attribute
    (defaulting to `ltr`, rejecting empty or unknown direction arguments such
    as `:dir(sideways)`), returned `false` for `:state()`, and left
    `:host-context()` as `main` has it.
- **`tests/suites/1119-invalid-selector-in-rule-drops-from-cascade.cpp`**:
  - Added suite `invalid_selector_in_rule_drops_from_cascade` covering all Row 161
    and `hh` `:not()` invalid cases, valid `:not()` controls, `:has()` /
    `:nth-[last-]child(... of ...)` matching and specificity / invalid rejection,
    `:lang()` / `:host()` / unknown pseudos / bare functionals / empty `#`/`.` /
    malformed attributes / dangling combinators, `:focus-visible` and `:dir(ltr)`/
    `:dir(rtl)` inheritance (including Shadow DOM host and `:dir(sideways)`/`()`
    rejection), Shadow DOM `<style>`, and regression guards (`776`, stray `;`,
    empty-string attributes, `:is(p::before)`).

## Verification

- `make suite SUITE=tests/suites/1119-invalid-selector-in-rule-drops-from-cascade.cpp`:
  **1 / 1** suite passes (`invalid_selector_in_rule_drops_from_cascade`).
- `make -j1 test`: **1011 / 1011** engine test suites + **114 / 114** cross-origin checks pass (`0` failures).
- `make diff-selectors`: **400** cases, **3160** selectors, **794** pairs (`5542 agree, 0 disagree, 0 cascade drift`).
- `make dom-conformance`: **678 / 678** (`100.0%`).
- `make wpt`: **9570 / 9824** subtests pass (`254` listed failures, `0` unlisted).
- `make reftests`: **363 / 502** agree (`139` ledger pairs exact, `0` regressions).
- Chromium `158.0.0` trials (`tools/watch/try.sh --cases ' | '` against `origin/main`):
  - `hh` (`309` lines / `45` cases): `main 73, with it 71; mended 2, LOST 0` (`cases: main 14, with it 16; LOST 0 case(s)`).
  - `hhc` (`155` lines / `23` cases): `main 102, with it 97; mended 5, LOST 0` (`cases: main 1, with it 6; LOST 0 case(s)`).
  - `cs` (`2739` lines): `mended 104`, `36` lost lines all covered (`30` lines of `main`'s 15 unknown `Selector.cpp` pseudo-classes + `6` lines of Row 160), `0` lost lines of its own; `15/15` timing rows (`t.js`) even with `main`.
  - `probe` (`50` lines): `mended 17, LOST 0`; `probe2` (`20` lines): `mended 5, LOST 0`; `probe3` (`19` lines): `mended 13, LOST 0`.
- `make -j2 asan-build` and `make -j1 asan-suite` (`ASAN_OPTIONS=detect_leaks=0`):
  **6 / 6** targeted suites pass under ASan + UBSan (`1119` `invalid_selector_in_rule_drops_from_cascade`, `776` `backdrop_is_author_addressable`, `930` `getcomputedstyle_answers_for_before_and_after`, `735` `lang_matches_and_attribute_values_fold`, `1018` `getcomputedstyle_applies_a_host_rule_to_the_host`, `1047` `an_attribute_selector_keeps_its_spacing`).
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, and `python3 tools/ci/check_numbers.py`.

## What is still open

- Top-level unforgiving comma-list dropping (`div:has(p), p:has(:has(span))` vs
  `tests/suites/776-backdrop-is-author-addressable.cpp` line 127 retaining
  `dialog::backdrop` alongside `::backdrop span`), forgiving `:is()` / `:where()`
  (Row 160), and `SelectorList::parse` nested-`:has()` propagation across `:not()`
  in `div:has(:not(:has(span)))` (`src/dom/Selector.cpp`).
