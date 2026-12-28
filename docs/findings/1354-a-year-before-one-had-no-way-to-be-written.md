# Finding 1354: a year before one had no way to be written

**Date:** 2026-12-22
**Phase:** [`1354`](../phases/1354-intl-datetimeformat-at-the-ends-of-a-date-s-range.md)

`Intl.DateTimeFormat` answered `April 20, -271821` for the smallest time a
`Date` holds. That is a string no browser produces and no reader can parse: a
browser's calendar has no year 0 — year 0 is 1 BC, year -1 is 2 BC — so the
year it prints for a date before year 1 is `1 - year`, and the date at the
bottom of the range is `April 20, 271822` in every locale this engine carries.

## Why nothing had caught it

Phase 1321's suite measured 208 strings and the landing session's trial of it
against Chromium agreed on 102 more, and neither saw this, because the case
needs three things at once: a date before year 1, a locale pattern that prints
the year as more than two digits, and a reader who knows the proleptic rule.
The trial did see it — printed as a `left` item, not a regression — and the
work of answering it is this phase.

The two answers beside it are the same shape of miss:

- **`8.64e15 + 1` formatted.** The conversion floored milliseconds to seconds,
  and one millisecond past the end floors to the same second as the end
  itself, so the last representable time and the first non-time looked
  identical. `TimeClip` draws the line at the millisecond; the fix is to check
  the millisecond.
- **`en-GB` said `Sep`.** `Sept` is the only month, in the only locale here,
  whose short form is not three letters, and the table took `en-US`'s
  spelling — a row a reader cannot tell is wrong without the CLDR data or the
  oracle in front of them.

## What the proleptic rule actually says

Measured, one value at a time, from Node v22.22.3:

| time | year in the string |
| :--- | :--- |
| `-8.64e15` (the smallest) | `271822` |
| year 0 (`0000-01-01T00:00:00Z`) | `1` |
| year -1 | `2` |
| year -44 | `45` |
| year -100000 | `100001` |

and `yy` truncates *that* number rather than the internal one, which is why
year -100000 prints `1/2/01` in a `short` pattern and `January 2, 100001` in a
`long` one. No era is printed in these styles, so `1 BC` never appears: the
year is the whole answer.

## What this finding does not claim

That `Intl.DateTimeFormat` now agrees with a browser everywhere. It agrees at
both ends of the range in four locales over the `dateStyle` patterns; the
component options, a time zone other than `UTC` or the process's, `formatRange`
and other calendars are still open in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
