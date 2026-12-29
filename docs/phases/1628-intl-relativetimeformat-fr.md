# Phase 1628: `Intl.RelativeTimeFormat` for French

ROADMAP.md row 10 (Unicode / `Intl`);
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1628](../findings/1628-french-relative-time-had-no-patterns.md).

## What was wrong

`Intl.RelativeTimeFormat` accepted `en`, `en-US`, `en-GB`, `de` and `de-DE`,
but refused `fr` and `fr-FR` with a `RangeError`. French was already present
in `NumberFormat` and `DateTimeFormat`; it had no relative-time patterns.

## What changed

`src/js/BuiltinsIntl.cpp` adds exact `fr` and `fr-FR` locale acceptance and
French patterns for all eight units in `long`, `short` and `narrow`, for both
`always` and `auto`. The implementation keeps the existing number rounding and
argument conversion, but emits French decimal commas, U+202F grouping, the
short style's U+00A0 unit separator for seconds through days, narrow `+`/`-`
literals, and the French auto words, including `aujourd’hui` and the distinct
short/narrow year forms. French plural selection uses the rounded integer part
(0/1 are singular) and preserves ICU's observed 18-digit operand boundary. The
French path expands the general shortest decimal form: `1e18+128` prints
`…100`, not the binary tail `…128`. English and German behavior is unchanged.
`ja`, other French regions and
`supportedLocalesOf` remain outside this phase.

## Verification

- `tests/computed/1628-relativetimeformat-fr.{html,js}` is a standalone oracle
  with 1,196 lines; Node v22.22.3 and Chromium 158 agree on all of them. The
  baseline differs on 1,193 lines; the candidate mends 1,193, with zero LOST.
- `tests/suites/1628-intl-relativetimeformat-fr.cpp` pins all units and styles,
  the auto words, plural and rounding edges, exact `formatToParts` literals,
  locale tags, and English/German controls.
- Existing English/German suites now assert that French is accepted rather than
  refused. The targeted ASan/UBSan suite passes (the 3.9 GB sandbox restricts
  its compilation to this suite with `SUITE_FILES=tests/suites/1628-intl-relativetimeformat-fr.cpp`).
- The full unit set passes as two sequential stretches: 1,384 engine suites and
  114 cross-origin checks. The single-process run twice hit the unrelated
  worker startup timeout at 3,714 MB; the worker suite passes by itself.
- Conformance: DOM trees 1,973/1,973, JS 1,202/1,203, DOM 678/678, URL
  1,188/1,188, XML 1,718/1,718; WPT 19,735/20,800 with zero unlisted
  failures. Four HTML differentials have zero differences; XML differential
  has zero DIFFER across 4,000 documents. `make fuzz` passes: 400 parser
  mutations, 400 pipeline runs, 600 XML mutations, 2,400 media cases, 5,009
  color inputs, 2,000 Brotli mutations and 207 network cases, zero findings.

Run:

```sh
node tests/computed/1628-relativetimeformat-fr.js
make -j2 suite SUITE=tests/suites/1628-intl-relativetimeformat-fr.cpp
TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1628-relativetimeformat-fr
make -j2 test-in-stretches STRETCHES=balanced \
  UNIT_SUITE_CUTS=worker_mime_policy_enforces_javascript_content_types UNIT_SUITE_LATE=1
make -j2 asan-suite SUITE=tests/suites/1628-intl-relativetimeformat-fr.cpp \
  SUITE_FILES=tests/suites/1628-intl-relativetimeformat-fr.cpp
```

## Still open

Japanese and `Intl.RelativeTimeFormat.supportedLocalesOf`; other French region
tags are not claimed. The broader `Intl` remainder stays in the task file.
