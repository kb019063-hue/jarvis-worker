# Phase 1354: `Intl.DateTimeFormat` at the ends of a `Date`'s range

Row: this phase continues [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md);
[finding 1354](../findings/1354-a-year-before-one-had-no-way-to-be-written.md).

## What was wrong

Phase 1321 built `Intl.DateTimeFormat` and the landing session's trial of it
against Chromium 158 (`LOST 0 of 76`) left three answers that were still not
the browser's. None of them is reachable from a page printing today's date,
which is why 208 measured strings and a trial of 102 agreed before they were
seen:

- **A date before year 1 printed a negative year.** `new Date(-8.64e15)` — the
  smallest time a `Date` holds — answered `April 20, -271821` where Chromium
  answers `April 20, 271822`. A browser's calendar has no year 0: year 0 is
  1 BC, year -1 is 2 BC, and the year a date *prints* is `1 - year` for
  anything at or before year 0.
- **One millisecond past either end was a time.** `format(8.64e15 + 1)` and
  `format(-8.64e15 - 1)` answered strings instead of the standard's
  `RangeError`, because the fields conversion floored to seconds and
  `8.64e15 + 1` floors to the same second as `8.64e15`. `TimeClip` says
  anything outside ±8,640,000,000,000,000 ms is `NaN`, and a `NaN` time is the
  `RangeError` phase 1321 already raised for `NaN`.
- **`en-GB`'s short September is `Sept`.** CLDR carries `Jan Feb Mar Apr May
  Jun Jul Aug Sept Oct Nov Dec` for that locale — the one month in the one
  locale whose short form is longer than three letters — and the table said
  `Sep`, which is `en-US`'s.

## What changed

`src/js/BuiltinsIntl.cpp`, three places:

- `proleptic_year(year)`: `year <= 0 ? 1 - year : year`, used by the `y`/`yyyy`
  and `yy` renderings — so the two-digit form truncates the *proleptic* number,
  as ICU does: year -100000 prints `1/2/01`, year 275760 prints `9/13/60`, and
  the numeric default keeps every digit (`9/13/275760`). No era is printed:
  none of these patterns carries `G`, and ICU prints none for them either.
- `fields_from_time`: `std::fabs(ms) > 8.64e15` is a `RangeError`, ahead of the
  `time_t` conversion that had been floored past the bound.
- `en-GB`'s `months_short[8]` is `Sept`.

## What it was measured with

`tests/suites/1354-intl-datetimeformat-bce-years-and-clip-bounds.cpp` holds
**154 strings read out of Node v22.22.3**: both ends of a `Date`'s range, year
0, year -1, year -44, year ±100,000 and the sixteen `dateStyle`/default answers
in all four locales, plus every month's short name in every locale — which is
where `Sept` sits — and the two-digit year on both sides of zero. It also
asserts that ±8.64e15 formats, that one millisecond past each end is a
`RangeError` in both `format` and `formatToParts`, that no `era` part is ever
emitted, and that a two-digit year below 100 keeps its zero (`1/2/05`).

`make suite SUITE=intl_datetimeformat_answers_bce_years_and_the_clip_bounds`
**passes**; on `main` before this phase the same suite fails on its first row,
because `April 20, 271822` is `April 20, -271821` there (measured on both
trees with the same binary path, one `make all` apart).

- The whole unit suite: **1194 of 1194** suites pass — one more than `main`'s,
  since this branch adds one suite file — run under `ulimit -s 65536` because
  suite 901 walks ten thousand frames past the sandbox's default 8 MB stack.
  No corpus this repository vendors prints a date before year 1, so HTML
  construction, DOM, URL, WPT, JS, reftests and test262 have nothing to move
  here; CI's lanes run them.

The engine was built `-O0` (`CXXFLAGS="-std=c++20 -O0 -Iinclude -MMD -MP"`); the
`-O2` default does not finish a full build in a working session on this
sandbox's two cores.

## What is still open

The rest of `Intl` — the component options (`weekday`, `year`, `month`, …), the
IANA time-zone database, `formatRange`, other calendars, a fifth locale — is
unchanged and still listed in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
This phase closes the three items that task file took from the trial, nothing
more.
