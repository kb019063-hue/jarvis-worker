# Phase 1507: `Intl.RelativeTimeFormat` for `en` and `en-US`

ROADMAP.md row 10 (Unicode / `Intl`);
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1507](../findings/1507-intl-relativetimeformat.md).

## What was wrong

`Intl.RelativeTimeFormat` did not exist, so `new Intl.RelativeTimeFormat()`
threw `TypeError: Intl.RelativeTimeFormat is not a constructor`.

## What changed

- `src/js/BuiltinsIntl.cpp`: `Intl.RelativeTimeFormat` with `new` required,
  `locales` and `options`, and the prototype's `format`, `formatToParts` and
  `resolvedOptions`.
  - Styles `long`, `short` and `narrow`; numeric `always` and `auto`.
  - Units are singular or plural (`day` and `days`); any other name is a
    RangeError, as is a non-finite value.
  - Numbers are formatted with the engine's en-US number formatter: grouping, and
    up to three fraction digits.
  - `formatToParts` splits the number into integer, group, decimal and fraction
    parts, each with its `unit`, and the words around it as literals.
- The rounding rules are in the finding: the number is rounded half to even on
  its shortest decimal form, and the `auto` words are chosen at 17 significant
  digits rounded to two fraction digits.
- `tests/suites/1507-intl-relativetimeformat.cpp`: one suite of 1,104 `format`
  answers (every style, numeric mode and unit at values that test the rounding),
  240 `formatToParts` answers, and the API checks.

## Scope

Only `en` and `en-US` are built. Any other locale is refused with a RangeError,
rather than answered in English. `Intl.RelativeTimeFormat.supportedLocalesOf` is
not built: its answer depends on the locales that are, so it is left out rather
than wrong.

## Verification

- Against **Node v22.22.3**: 586 `format`/`formatToParts` strings on the
  rounding edges, 30,336 lines of the full matrix with random values, and 10,296
  lines with more values, all identical.
- The API against Node: 30 of 30 identical.
- The suite, run under Node, fails only the two deliberate refusals (`de` and
  `en-GB`), which Node answers.
- `make test` and the repo checks: see the pull request.

## Not done

Other locales, `supportedLocalesOf`, the `en-GB` and `en-AU` variants, and
`Intl.DurationFormat`, which Node 22 does not ship, so it cannot be measured
against it. Row 10 stays open.
