# Finding 837 — an invalid value was stored under its CSS property

Status: **closed by Phase 837**. The Phase 814 declaration-API differential had
41 answers in fifteen operations where Litebird stored a declaration both
jsdom 31.0.0 and Chromium 158.0.0 refused. The 41 answers were three routes to
the same CSSOM §6.6.1 requirement: a declaration whose value does not parse for
its property is not added to the declaration block.

## What was wrong

`normalize_value()` in `src/js/DomStyleBindings.cpp` checks a value against
`property_rules()`, but these cases bypassed or mis-specified that grammar:

- `width`, `height`, physical offsets, physical margins and `flex-basis` shared
  a keyword list. That let `width: content` through even though `content` is the
  special flex-basis keyword, and also gave offsets and margins intrinsic-size
  keywords that their grammars do not take.
- `decompose("flex", …)` inferred a candidate basis from any otherwise
  unclassified token and wrote it to `flex-basis` without validating the
  longhand. Thus `flex: display` became `flex: 1 1 display`.
- `text-decoration-line` had no rule and fell through to the free-text path;
  `underline dotted red` was kept as a value even though it mixes the line,
  style, and color components of a different property.

The ledger counted 29 answers for invalid `width` values, 8 for the invalid flex
shorthand, and 4 for the longhand given shorthand tokens. Each affected
operation contributes its value and/or serialization and declaration count.

## What closed it

Phase 837 gives width/height their intrinsic-size keyword set, limits offsets
and margins to `auto` or a length-percentage, and keeps `content` on
`flex-basis`. It adds a list grammar for `text-decoration-line`, including the
CSS Text Decoration 4 `spelling-error` and `grammar-error` keywords, and runs a
parsed flex basis through the same `normalize_value("flex-basis", …)` check as a
longhand write. The check happens before any shorthand longhands are stored, so
refusal does not leave a partial map or replace an earlier valid declaration.
`flex-basis: content` and the `text-decoration` shorthand remain accepted.

The suite
`tests/suites/837-a-value-the-grammar-does-not-take-is-not-stored.cpp` asserts
these refusals, non-mutation, and the neighboring valid forms.

## What it cost, and how it was measured

`make diff-style-api` on the 200-case Phase 814 corpus reports **28
disagreements**, down from 69: the 41 ledger lines for this cause went stale,
with no new disagreements. The exact output is:

```
200 cases, 4340 graded answers, 73 excluded, 28 disagreements, 0 unanswered, 0 refusals
ledger    28 line(s); 28 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

`make diff-style-api-mutation` still passes its control: 200 cases perturbed,
the engine's answer moved in 160, and 40 cases moved nothing; every moved answer
was reported and no untouched answer was. The focused suite passes alone with
`make -j2 suite SUITE=tests/suites/837-a-value-the-grammar-does-not-take-is-not-stored.cpp`.

## What remains open

The three other causes found by Phase 814 are separate tasks: vendor-prefixed
properties, the `font` shorthand's longhand set, and `text-decoration`'s
missing `text-decoration-thickness`. The general fallback for CSS properties
without a local grammar is not made into a complete CSS parser here.
