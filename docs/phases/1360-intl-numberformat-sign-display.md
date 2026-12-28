# Phase 1360: Intl.NumberFormat sign display

ROADMAP.md Wave 2 row 10; [finding 1360](../findings/1360-numberformat-ignored-sign-display.md).

## What was wrong and what changed

`Intl.NumberFormat` ignored `signDisplay`, so a requested plus was absent,
`never` still printed a minus, invalid values did not throw, and
`resolvedOptions()` omitted the option. It now reads and validates `auto`,
`always`, `never`, `exceptZero`, and `negative`, exposes the selected value,
and selects the sign after the number has been rounded. The last two modes
therefore suppress a minus on negative zero, including a negative number
rounded to zero. NaN and infinities go through the same sign and style
patterns as finite values; a percent sign or currency is not lost.

## Verification

- `TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1360-intl-number-sign`:
  Chromium 158, 975 readings, 459 mended, LOST 0. Four locales, three styles,
  five modes, rounded zero, both infinities, NaN, invalid values and getters;
  Node v22.22.3's independently recorded outputs agree with the browser.
  The post-merge baseline uses the same objects with `BuiltinsIntl.cpp` from
  main `51daeef48`; the result was unchanged after merging main.
- `make -j2 -l1 suite SUITE=tests/suites/1360-intl-numberformat-sign-display.cpp`:
  one suite passed, covering all five modes, negative and rounded zero,
  non-finite values, percent and currency affixes, validation and getters.

- `python3 tools/conformance/run_test262.py --jobs 2 --binary before=/tmp/watch/pm/litebird --binary now=build/litebird intl402/NumberFormat`:
  73 → 86 / 251 pass, 13 gained and 0 lost on pinned test262 `2e58f87d8350`.

- After merging main `51daeef48`, `make -j2 -l1 test`: 1,203 suites and
  114 cross-origin checks pass.
  Tree construction: 1,973/1,973; JS: 1,201/1,203; DOM: 678/678;
  URL: 1,188/1,188; XML: 1,718/1,718. `make -j2 -l1 wpt`:
  10,128/10,384, 256 listed failures, 0 unlisted; `diff-trees` gives
  6,000 equal trees against corrected parse5. `diff-xml`: 0 differences on
  4,000 documents, and 3,000/3,000 round trips (requires `lxml`).

- `make -j2 -l1 asan-suite SUITE=tests/suites/1360-intl-numberformat-sign-display.cpp`
  and `make -j1 fuzz` pass, including 2,400 media cases. `check_suites.py`,
  `check_docs.py --base origin/main` and `check_numbers.py` pass. Main later
  moved from `51daeef48` to `2fcd5e95f` only in README counts; the tested
  engine and suite sources did not change.

## Still open

This is limited to the existing four locale patterns and existing decimal,
percent and currency styles. Notation, significant digits, unit and accounting
formats, newer rounding options, `formatToParts`, and wider locale support
remain in [the Intl task](../tasks/1311-the-rest-of-intl.md).
