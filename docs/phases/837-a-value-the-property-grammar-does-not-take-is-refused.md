# Phase 837 — a value the property's grammar does not take is refused

Phase 814's declaration-API differential found 41 answers across fifteen
operations where this engine stored a declaration both jsdom 31.0.0 and
Chromium 158.0.0 rejected. Three paths led to the same CSSOM §6.6.1 rule: a
value that does not parse for its property is not added to the declaration
block.

- `width: content` borrowed `content` from the shared keyword list for
  `flex-basis`.
- `flex: display` treated an unclassified identifier as the shorthand's
  `flex-basis`, then expanded and stored it without asking that longhand's
grammar.
- `text-decoration-line: underline dotted red` had no property rule, so the
  fallback stored the entire string even though `dotted` and `red` belong to
  other parts of the `text-decoration` shorthand.

## What changed

`width` and `height` now have their own intrinsic-size keyword lists. Insets and
margins take only `auto` or a length-percentage; `content` remains on
`flex-basis`, the property whose grammar accepts it. `text-decoration-line` has
a rule for `none` or a space-separated sequence of distinct line keywords:
`underline`, `overline`, `line-through`, `blink`, `spelling-error`, and
`grammar-error` (CSS Text Decoration 4). It refuses tokens such as `dotted` or
`red`, duplicates, and `none` combined with another line. The `flex` shorthand's
candidate basis now passes through `normalize_value("flex-basis", …)` before any
longhand is stored, so shorthand and longhand writes share the same refusal. A
refused write leaves both an empty map and any pre-existing valid entries
unchanged; `flex-basis: content` and the valid `text-decoration` shorthand
still work.

The focused regression suite is
`tests/suites/837-a-value-the-grammar-does-not-take-is-not-stored.cpp`.

## What was measured

The pinned Phase 814 corpus is the measurement. All 41 answers in this cause
became agreements, with no new disagreement:

```
make diff-style-api
200 cases, 4340 graded answers, 73 excluded, 28 disagreements, 0 unanswered, 0 refusals
ledger    28 line(s); 28 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

The ledger dropped from 69 to 28 lines (41 removed). The mutation control still
reports every changed answer and no untouched one:

```
make diff-style-api-mutation
mutation  200 case(s) perturbed; the engine's answer moved in 160, and 40 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

The new suite passes alone:

```
make -j2 suite SUITE=tests/suites/837-a-value-the-grammar-does-not-take-is-not-stored.cpp
one_suite: 1 suite(s) passed, each alone: a_value_the_property_grammar_does_not_take_is_not_stored
```

## What remains open

This closes the selected 41-answer cause in Phase 814's pinned corpus. The
other Phase 814 causes — vendor-prefixed properties, the `font` shorthand's
longhand set, and `text-decoration`'s missing `text-decoration-thickness` —
remain in their own task files. This phase does not turn the general fallback
for every unruled CSS property into a complete CSS grammar.
