# Two selector gaps the differential recorded and did not fix

**Selector differential, landed in Phase 733**
([phase](../phases/733-a-selector-differential-asks-the-same-questions-in-three-implementations.md),
[finding](../findings/733-the-engine-never-matches-lang-and-reads-html-attribute-values-byte-for-byte.md)):
`tools/selectors/gen_cases.py` writes a tree and a selector list from a grammar,
the same program runs in Litebird, in jsdom's nwsapi and in Blink, and a selector
is graded only where the two references agree. `make diff-selectors` reports
3,160 selectors graded, 3,138 agreeing and 22 in `tests/selectors/ledger.txt`.
This lane is the oracle; the defects it found are somebody else's commit, and the
ledger is written so that fixing one is *visible*: the line turns `FIXED` and the
run is red until it is deleted, then `make diff-selectors-write` records what is
left.

Three things are open, in the order that makes the next one cheaper.

## 1. `:lang()` should match, and it is 12 lines of the ledger

`src/dom/Selector.cpp:377` folds `:lang` into the branch for argument-taking
pseudo-classes, which answers `Pseudo::Never` and skips the argument. `:lang()`'s
input is not exotic — the nearest `lang` (or `xml:lang`) on the element or an
ancestor, compared case-insensitively, with the subtag of `x-y` also a member.
The `|=` path in `match_attribute_value` already does the subtag half, so this is
a language lookup plus one call, not a new matcher.

`dir` and `state` in that same branch stay `Never` honestly: there is no shadow
tree to host `:host`/`:host-context` for a document the shell renders, and no
custom states. `:dir()` is a third thing — the `dir` attribute exists on the
element and is worth reading while the lookup for `:lang()` is being written.

Verify with `make diff-selectors`: the 12 `:lang(` lines must go `FIXED`, and the
10 that remain must be the attribute ones. A fix that only makes
`document.querySelectorAll(":lang(en)")` answer, while the author rule
`p:lang(en)` still does not apply, is half a fix — the finding shows how to ask
both halves (`getComputedStyle` on a page whose only rule is the selector).

## 2. An HTML attribute's value is compared byte for byte, in both matchers

Selectors fold the case of an attribute *value* for the legacy HTML attributes in
an HTML document, and this engine folds only what the `i` flag asks it to —
`src/dom/Selector.cpp:472` for the DOM API and `src/css/StyleResolver.cpp:1225`
for styling, two places, same omission. Names already have their own predicate,
`names_ignore_case` (`src/dom/Selector.cpp:442`), and a value-side rule belongs
beside it, keyed on the attribute name.

Whose rule `lang` and `type` are in has to be read from the standard before this
is written down as a requirement — the finding here is only that Blink and nwsapi
agree with each other and not with this engine, and that `data-kind` (not on any
such list) is treated case-sensitively by all three, which is what makes the
difference one rule and not a general case-folding bug. The 10 ledger lines are
the part of the corpus that already exercises it; widening the grammar's value
pools is what would tell whether the list is complete, and `gen_cases.py`'s
`ATTRS` is five lines.

## 3. The lane watches one of the two matchers

`document.querySelectorAll` answers from `SelectorList::matches`; what *applies*
answers from `StyleResolver::match_selector_impl`, and the second calls the first
only for `:not()`/`:is()`/`:has()` arguments and for specificity. Phase 733
probed that the two agree today on the two shapes above, and nothing checks that
they agree tomorrow. The natural extension is a fourth column in the same
program: for each generated selector, wrap it in a `<style>` rule that sets one
property on a matched element, and compare what `getComputedStyle` says with what
`matches()` said — that turns this lane into a check of the engine's own two
paths as well as of the three engines, and it needs no new oracle. It is refused
here only because the style side of the comparison needs the property's cascade
context (a `Never` in one path and a match in the other is exactly the difference
that would show up as "the rule did not apply because something more specific
won"), and reading that honestly is a bigger change to `run` than an oracle
should arrive with.
