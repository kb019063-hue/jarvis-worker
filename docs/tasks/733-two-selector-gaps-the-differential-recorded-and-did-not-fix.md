# Two selector gaps the differential recorded and did not fix

**Done in Phase 735 ([phase](../phases/735-lang-matches-and-html-attribute-values-fold-case.md),
[finding 735](../findings/735-the-nearest-language-and-the-forty-six-names.md)).**
Phase 733 built the selector differential and left the two gaps it found as the
next commit; Phase 735 is that commit. `make diff-selectors` now reads
`3160 graded: 3160 agree, 0 disagree … ledger: 0 recorded`, and the 22 lines of
`tests/selectors/ledger.txt` are gone — twelve of them `:lang(`, ten of them an
HTML attribute's value compared byte for byte.

## 1. `:lang()` matches, from the nearest language (was 12 lines)

`:lang()` parsed to `Pseudo::Never`. It now parses to `Pseudo::Lang` and matches
against the element's content language: the walk in `element_language`
(`src/dom/Selector.cpp`) goes up for the nearest `lang` on an HTML document (or
`xml:lang` on an XML one), stops at the first element carrying it, and treats an
empty value there as *no language*, not inherited past — measured against Chrome
158. `language_range_matches` matches a well-formed range exactly or up to a
subtag boundary (`en` matches `en-gb`, not `enc-bc`); a range or a language that
is not well-formed matches nothing. The argument is **one bare range**: Selectors
4 allows a comma-separated list of `<ident>`s or `<string>`s with an asterisk
wildcard, and both references reject all of it with `SyntaxError`, so the engine
takes what both references take and a list, a quote or an asterisk is an invalid
selector. [Finding 735 §3](../findings/735-the-nearest-language-and-the-forty-six-names.md)
records the measurements and the divergence. `dir`, `state`, `host` and
`host-context` stay `Never` honestly.

## 2. An HTML attribute's value folds case for the listed names (was 10 lines)

Both matchers compared a value byte for byte unless the `i` flag asked otherwise.
`html_attribute_value_ignore_case` now lists the **forty-six** attribute names of
HTML 4.16.2 whose values fold on an HTML element in an HTML document — `lang` and
`type` among them; `class`, `id`, `data-*`, `role`, `aria-*` and every other name
are compared as written, which is what the differential measured. `attribute_value_folds`
layers the two flags on top: `i` folds every attribute, `s` folds none, "regardless
of whether the value is invalid". The `s` flag is parsed where Chrome 158 rejects
it outright, and given the meaning the standard describes
([finding 735 §4](../findings/735-the-nearest-language-and-the-forty-six-names.md)).

## The two matchers, now one rule

The gap was missing twice — `src/dom/Selector.cpp` for the DOM API and
`src/css/StyleResolver.cpp` for styling — and section 3 of this task was that
"nothing checks that they agree tomorrow". Phase 735 made agreement structural
instead of checked: the five rules (`element_language`, `language_range_matches`,
`well_formed_language_tag`, `html_attribute_value_ignore_case`,
`attribute_value_folds`) are declared in `include/litebird/dom/Selector.hpp` and
called by **both** matchers, so a language or a folded value cannot mean one thing
in `querySelectorAll` and another in `p:lang(en)` without editing the shared rule,
which moves both at once. The suite asks both halves by hand — 30 `select` queries
and a `matches` pair over `SelectorList`, 23 `color_of` queries over `resolve_style` —
because a fix that only answered the DOM
API would be half a fix. Grading the cascade side *automatically* for every
generated selector (the fourth column section 3 proposed) was refused here for the
reason Phase 733 gave: it needs the property's cascade context read honestly, and
that is a bigger change to `run` than an oracle should arrive with. **It is not
refused any more** — [Phase 751](../phases/751-the-selector-differential-asks-its-engines-second-matcher.md)
built that column, and it was built the way the refusal asked it to be: the
property is never read as a *value*, only as a mark, one per selector so no rule
competes, with a canary per page and [a measurement of which properties the mark
can be read through at all](../findings/751-the-marker-pool-is-what-the-corpus-measured.md).

## Files

`include/litebird/dom/Selector.hpp`, `src/dom/Selector.cpp`,
`src/css/StyleResolver.cpp`, `src/css/CssParser.cpp`,
`include/litebird/css/StyleSheet.hpp`, `tests/test_suite.cpp` (one include),
`tests/suites/735-lang-matches-and-html-attribute-values-fold-case.cpp`,
`tests/selectors/ledger.txt` (emptied), `tools/selectors/diff_selectors.py`
(the mutation control's case cap, 120 → 240).

## Described in

[Phase 735](../phases/735-lang-matches-and-html-attribute-values-fold-case.md),
[finding 735](../findings/735-the-nearest-language-and-the-forty-six-names.md),
[Phase 751](../phases/751-the-selector-differential-asks-its-engines-second-matcher.md),
[finding 751](../findings/751-the-marker-pool-is-what-the-corpus-measured.md),
[finding 733](../findings/733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md);
HTML 4.16.2 "Case-sensitivity of selectors", Selectors 4 "The Language
Pseudo-class" and "Attribute selectors", RFC 5646 §2.1.

## Note

Closed for both gaps and for the two matchers agreeing on them by construction.
The differential graded the script side only and the cascade-side column stayed
refused; that refusal is what [Phase 751](../phases/751-the-selector-differential-asks-its-engines-second-matcher.md)
took, so the sentence above is history rather than a limit. The mutation
control's case cap moved with the emptied ledger — with the engine correct, one
class rename moves 17 answers over 120 cases, under the control's floor of 20, and
it failed as vacuous; 240 cases move 26, every one noticed, and the floor did not
move. The same control on the same 240 pages after Phase 751 moves 57, of which 31
are differences in the cascade column alone: the generator consumes more
randomness now, so a `case-00NN` at seed 1 is not the case those earlier counts
were taken over. The `:lang()` argument grammar and the
`s` flag are deliberate divergences from Selectors 4 and Chrome made to stay
with the two oracles that grade this engine — if an oracle adopts the
specification's grammar, the differential will refuse the case ("the references
differ among themselves") rather than fail it, and that is the signal to
revisit.
