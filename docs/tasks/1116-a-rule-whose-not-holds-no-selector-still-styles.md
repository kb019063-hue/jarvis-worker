# A style rule whose `:not()` holds what is no selector is dropped from the sheet and styles the page all the same

**Done in Phase 1119** ([phase](../phases/1119-invalid-selector-in-rule-drops-from-cascade.md), [finding](../findings/1119-cascade-kept-and-matched-invalid-not-arguments.md)): `CssParser::parse_selector` / `parse_simple_selector` and `StyleResolver::matches_simple_selector` now validate `:not()`, `:has()`, `:nth-child(… of …)`, `:nth-last-child(… of …)`, `:nth-of-type(… of …)`, `:is()`, `:where()`, `:matches()`, `:host()`, `:lang()`, unknown single/double-colon pseudo-classes and pseudo-elements, unclosed parentheses/brackets, empty `#`/`.`, malformed attribute expressions, and dangling/leading/consecutive combinators against `SelectorList::parse`, dropping invalid selectors from `sheet.rules` (`sel.invalid = true`), removing the literal `SimpleSelector` fallback inside `:not()` and `:host()`, evaluating compiled `:nth-[last-]child(… of …)` selectors with Selectors 4 specificity (`1` class + `S`), resolving `:dir(ltr)` / `:dir(rtl)` from the nearest HTML `dir` ancestor (defaulting to `ltr`, rejecting non-directionality arguments), and refusing `:focus-visible` when unfocused and `:state()`. All four `hhc` cases (`div:not(:bogus)`, `div:not(:has())`, `div:not(:has(p::before))`, `div:not(:has(:bogus))`) plus `div:not(:has(:has(span)))` and `:not(div:has(p:has(span)))` now drop from both `sheet.cssRules` and cascade styling (`not 7px`), with `0` lost lines across `hh`, `hhc`, and `make diff-selectors`.

Found by the landing session on 14 December 2026 on the pages that tried
#1007 (Quorvel), and older than it: `main` at `616a750` answers so
without #1007. In Chromium 158 such a rule is no rule: it is not in
`cssRules` and it styles nothing.

`<div id="a"><p><span></span></p></div>` and a style element with
`S { width: 7px } #d { width: 3px }`:

| S | | Chromium 158 | here |
| :--- | :--- | :--- | :--- |
| `div:not(:bogus)`, `div:not(:has())`, `div:not(:has(p::before))`, `div:not(:has(:bogus))` | `sheet.cssRules.length` | 1 | 1 |
| | `getComputedStyle(a).width` | not 7px | 7px |

So the sheet a script reads and the cascade that styles disagree: the
rule is gone from the first and applied by the second, to every `div`.
`querySelector`, `matches` and `closest` throw `SyntaxError` for these
four, as in the browser. The control page `hhc`: 4 selectors, 28 lines,
4 of them wrong here.

**Landed with #1007 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make"):
#1007 makes a `:has()` in the argument of a `:has()` no selector, and so
`div:not(:has(:has(span)))` is such a rule: 7px, where `main` took the
nested `:has()` for a selector, kept the rule, and had the width right
because the `div` does hold such a `p`. One line of the page `hh`. Both
pages are in the note of that day in #1007 (7690425774).

**Still open:** resolved in Phase 1119 for `:not()`, `:has()`, and `:nth-[last-]child(… of …)` cascade dropping (`tests/suites/776-backdrop-is-author-addressable.cpp` continues to preserve valid sibling selectors alongside invalid `::backdrop span` in top-level comma lists, and `SelectorList::parse` nested-`:has()` propagation across `:not()` in `div:has(:not(:has(span)))` remains a `Selector.cpp` concern).
