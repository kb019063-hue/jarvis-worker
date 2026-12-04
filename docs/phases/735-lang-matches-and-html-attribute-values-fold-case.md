# Phase 735 — The nearest language matches, and the values HTML lists fold case

**Finding:** [`docs/findings/735-the-nearest-language-and-the-forty-six-names.md`](../findings/735-the-nearest-language-and-the-forty-six-names.md)
**Task:** [row 3 of "Open tasks"](../../AGENTS.md) — *Two selector gaps the
differential recorded and did not fix*
([`docs/tasks/733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md`](../tasks/733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md)).
Phase 733 built the oracle and left the two gaps it found as the next commit;
this is that commit. The ledger it wrote — 22 selectors the two references,
agreeing with each other, said one thing and this engine another — is now empty.

## What was wrong

Two causes, recorded in [finding 733](../findings/733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md)
and worth 22 of the 3,160 graded selectors.

`:lang()` parsed to `Pseudo::Never`. The branch that takes an argument-taking
pseudo-class folded `lang` in with `:host`, `:host-context`, `:state` and `:dir`
and answered "matches nothing", so `document.querySelectorAll(":lang(en)")`
returned nothing on a page that was entirely in English, and — the same matcher
styles every page — an author rule `p:lang(en) { … }` applied to nothing.

An HTML attribute's *value* was compared byte for byte. Selectors fold the case
of a value for the legacy HTML attributes in an HTML document; this engine folded
only what the `i` flag asked it to, in two places that had to be kept in step by
hand — `src/dom/Selector.cpp` for the DOM API and `src/css/StyleResolver.cpp`
for styling. So `[lang=en]` did not match `lang="EN"`, and `[type=BUTTON]` did
not match `type="button"`, while both references matched.

## What changed

The fix is one rule per gap, asked by **both** matchers from the same function,
so the two paths that Phase 733 found missing the rule "in the same way" cannot
drift apart again.

| file | |
| :--- | :--- |
| `include/litebird/dom/Selector.hpp` | the script-facing AST carries `AttributePart::case_sensitive` and `PseudoPart::lang_range`; the five rules below are declared here so the cascade can call them |
| `src/dom/Selector.cpp` | `:lang()` parses to `Pseudo::Lang` and matches; `html_attribute_value_ignore_case`, `attribute_value_folds`, `element_language`, `language_range_matches`, `well_formed_language_tag` live here and are the single source of the rule |
| `src/css/StyleResolver.cpp` | `match_attr_operator` and the `lang` pseudo-class call those same five functions instead of carrying their own copy |
| `src/css/CssParser.cpp`, `include/litebird/css/StyleSheet.hpp` | `AttributeMatch` records the `i` flag (`ignore_case`) and the `s` flag (`case_sensitive`) so the cascade folds what the selector asks it to |
| `tests/test_suite.cpp` | one include, `litebird/dom/Selector.hpp`, so a suite may name `SelectorList` |
| `tests/suites/735-lang-matches-and-html-attribute-values-fold-case.cpp` | the suite: 30 `select` queries and a `matches` pair over `SelectorList`, 23 `color_of` queries over `resolve_style` |
| `tests/selectors/ledger.txt` | the 22 lines, deleted by `make diff-selectors-write` |
| `tools/selectors/diff_selectors.py` | the mutation control's case cap, 120 → 240 — the only change outside the two matchers, and a consequence of emptying the ledger (below) |

`:lang()` now walks up for the nearest `lang` (an HTML document) or `xml:lang`
(an XML document), stops at the first element carrying it, and treats an empty
value there as *no language* — not inherited past, measured against Chrome 158.
A well-formed range matches its language exactly or up to a subtag boundary
(`en` matches `en-gb`, not `enc-bc`); a range or a language that is not
well-formed matches nothing. The forty-six names of HTML 4.16.2 fold their
values' case on an HTML element in an HTML document whatever the `i` flag asks,
the `i` flag folds every attribute, and the `s` flag folds none of them —
including the listed ones, which is what `s` is for.

## The divergence, stated plainly

Selectors 4 lets `:lang()` take a **comma-separated list** of ranges, each an
`<ident>` **or a `<string>`**, with an asterisk for wildcard first-subtag
matching and RFC 4647 extended filtering after canonicalisation. **Both references
of the differential reject all of it.** Chrome 158 answers `SyntaxError` to
`:lang(en, fr)`, to `:lang("en")` and to `:lang(*-Latn)`; nwsapi 2.2.28's grammar
is one bare range of word characters and hyphens. The engine takes what both
references take — one bare range — and a list, a quote, an asterisk or an empty
argument is an invalid selector. This is a deliberate divergence from Selectors 4
made to stay with the two oracles, and [the finding](../findings/735-the-nearest-language-and-the-forty-six-names.md)
records it with the measurements. The `s` flag is a second, smaller one: Chrome
158 rejects `[type=button s]` outright, and this engine has always parsed it and
now gives it the meaning the standard describes.

## The control that grades the grade, recalibrated

The differential's perturbed-tree control renames the class `alpha` to `alphb`
in the engine's copy of every page — the references get the pages as generated —
and refuses to believe its own result unless the perturbation moved at least 20
answers, because a control that moves three proves nothing. The floor of 20 was
calibrated on a corpus where the engine itself was wrong on about ten selectors,
and those wrong answers counted towards what moved: Phase 733 measured 27.

Emptying the ledger emptied those ten. The perturbation now moves 17 answers
over 120 cases — below the floor, so the control failed as *vacuous* in CI, with
all 17 of them, as the run said, in the harness's failure list. The control's
own advice is to raise `--count`, and the cap of 120 at the call site is what
made that advice impossible to follow. The cap is now 240, which moves 26,
every one noticed. The floor did not move and the count is deterministic — the
seed, the corpus and both pinned references fix it — so this is not a number
tuned to pass: a differential that swallowed wrong answers would still report
`MISSED`, and a perturbation that moved fewer than 20 still fails the run.

## How it was verified

Three commands, and the number each prints.

```
$ make diff-selectors
Selector differential — 400 cases, 3160 selectors asked, against jsdom 31.0.0 (nwsapi) and Blink
  3160 graded: 3160 agree, 0 disagree; 0 cases refused; not graded: 0 …
  ledger: 0 recorded, and exactly those this run
```

Every one of the 22 previously-disagreeing selectors now agrees, and "not graded:
0 because the references differ among themselves" is the line that matters most:
on this corpus Blink and nwsapi say the same thing about all 3,160, and this
engine now says it with them. The ten controls and the perturbed-tree control of
Phase 733 still pass, so the lane still knows how to fail.

```
$ python3 tools/ci/one_suite.py build/test_suite lang_matches_and_attribute_values_fold
Running test: lang_matches_and_attribute_values_fold... PASSED
```

The suite asks the two halves separately, because a fix that only answered
`querySelectorAll` while `p:lang(en)` still did not apply would be half a fix
(finding 733 §1): 30 `select` queries and a `matches` pair over `SelectorList`,
then 23 `color_of` queries over `DocumentStyles::build_resolver` + `resolve_style`,
where a matched element takes the rule's colour and an unmatched one keeps the
colour it had before. The negative half asserts the rule's colour is *absent* rather than that
a particular colour is present — `color` inherits and the UA sheet gives `body`
one of its own, so pinning the default would tie the suite to the UA sheet rather
than to `:lang()`.

```
$ make test
All 757 engine test suites passed successfully!
```

The new suite is in that count. (The published suite figure in `README.md` is
the landing session's to refresh, `make metrics-suites`; this branch adds one and
leaves the marker for it.) `make diff-selectors-write` empties the ledger and a
following `make diff-selectors` exits 0 with `ledger: 0 recorded`.

## What is still open

`:dir()`, `:host()`, `:host-context()` and `:state()` stay `Never`, honestly:
there is no shadow tree for a document this shell renders, no custom states, and
no oracle of this repository asks a direction question yet. The differential
still grades the **script** side of the matcher — `querySelectorAll`, `matches`,
`closest` — and not the cascade side; section 3 of the
[task](../tasks/733-two-selector-gaps-the-differential-recorded-and-did-not-fix.md)
proposed a fourth column that compares `getComputedStyle` with `matches()` for
every generated selector. Phase 735 made that less necessary for *these two
rules* — both matchers now call the same functions, so they cannot disagree about
a language or a folded value without a change to the shared rule, which moves both
at once — and the suite covers both halves by hand. Grading the cascade side
automatically for *every* selector is still a larger change to `run` than an
oracle should arrive with, and stays refused for the reason Phase 733 gave.
