# Phase 1364: the component options answer their own patterns

Row: this phase continues [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md);
[finding 1364](../findings/1364-a-month-name-decides-how-a-date-meets-a-time.md).

## What was wrong

Phase 1321 built `Intl.DateTimeFormat` over four locales with `dateStyle` and
`timeStyle`, and refused every component option — `weekday`, `era`, `year`,
`month`, `day`, `hour`, `minute`, `second`, `timeZoneName` — with a
`RangeError` that named it. That was the honest answer while the patterns were
missing, and it left the options a page actually passes unanswered: a page that
wants `{year: 'numeric', month: 'long'}` got nothing, and one that wants
`{hour: 'numeric', minute: 'numeric'}` got nothing.

`hour12` was refused too whenever it disagreed with the locale's own clock, so
`new Intl.DateTimeFormat('en-GB', {hour12: true})` threw where a browser
answers `3:04 am`.

## What changed

`src/js/BuiltinsIntl.cpp` now carries CLDR's *available formats* for these four
locales: fourteen date field sets and nine time ones per locale, read out of
Node v22.22.3 one option set at a time.

- **A width widens a run and never narrows it.** `en-GB` asked for a numeric
  year, month and day prints `02/01/2026`, so `resolvedOptions` answers
  `month: "2-digit"` and `day: "2-digit"`: the width reported back is the width
  the pattern prints, not the one the caller asked for. `en-US` in the same
  request prints `1/2/2026` and answers `numeric`.
- **A text month is its own field set beside a year or a day**, and it changes
  the join: `January 2, 2026 at 3:04 AM` against `1/2/2026, 3:04 AM`, with a
  bare space for a French numeric date, as its `short` style has.
- **`hour12` picks the clock** rather than being refused, in either direction:
  `en-GB` prints `3:04 am` and `en-US` with `hour12: false` prints `03:04`. Its
  `resolvedOptions` follows (`hourCycle: "h12"`/`"h23"`).
- **The era is a suffix, not a field set** — `2026 AD`, `1/2/2026 BC` — with
  four exceptions where ICU spells it otherwise: a French or German month and
  day put it first (`ap. J.-C. 02/01`), and a German numeric year, month and day
  pads where the same set without an era does not (`02.01.2026 n. Chr.` against
  `2.1.2026`).
- **German keeps two sets of short names.** `{month: "short"}` answers `Jan` and
  `{weekday: "short"}` `Fr`, where a date prints `Jan.` and `Fr.`; the other
  three locales have one set. English `{era: "narrow"}` is `A`/`B`, French and
  German fall back to the abbreviated names.
- **`timeZoneName` on its own** keeps the locale's default date: `1/2/2026, UTC`.

Four options are still refused by name, because a pattern this engine has no
data for would be a guess: `dayPeriod`, `fractionalSecondDigits`, `hourCycle`
and the `shortOffset`/`longOffset`/`shortGeneric`/`longGeneric` zone names. Each
`RangeError` names the option and points at the task list, and the suite asserts
that it does.

## What it was measured with

Two sweeps of Node v22.22.3, both read in full and both reproduced exactly:

- **152 rows**, one per (locale, option set): thirty-eight option sets over the
  four locales, each pinning the formatted string *and* the object
  `resolvedOptions` answers. After the work, `diff` against the engine is 0.
- **365 rows** over six times — a morning and an afternoon of 2 January 2026,
  year −1000, year 0, the smallest time a `Date` holds (year −271821) and the
  last second of 2026 — for the era forms, the narrow namings and a full date
  and time with a zone name. After the work the only differences are the four
  options this phase refuses on purpose.

`tests/suites/1364-component-options-answer-their-own-patterns.cpp` carries 152
rows of the first sweep, 144 of the second (the era forms at all six times), the
invalid-width and mixed-style `RangeError`s, the four refusals, the parts of a
full date and time in the order they print, and a row each for what 1321 already
answered. The 1321 suite's three rows that pinned the old refusals now pin the
answers.

The full unit suite passes: `./build/test_suite` answers `All 1203 engine test
suites passed successfully!`

## What is still open

- `dayPeriod` (`in the morning`), `fractionalSecondDigits` and `hourCycle`.
- `hour12` against a `timeStyle`: a style is one fixed pattern per locale here,
  so a request for the other clock is still a `RangeError` (a Node formatter
  answers `15:04` for `{timeStyle: "short", hour12: false}` in `en-US`).
- The generic and offset `timeZoneName` spellings, which need zone data this
  engine has not got (the time-zone database is the next item in
  `docs/tasks/1311-the-rest-of-intl.md`).
- A field set this phase has no pattern for is a `RangeError` naming it rather
  than a guess: `{minute, hour}` is fine, `{second, minute, hour, day}` is not,
  and CLDR's own ordering of the sets it does have is what the table holds.
- A fifth locale, `formatRange`, and `Date.prototype.toLocaleString` routing
  through `DateTimeFormat`.
