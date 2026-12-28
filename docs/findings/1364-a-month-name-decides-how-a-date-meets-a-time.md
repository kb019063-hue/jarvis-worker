# Finding 1364: a month's name decides how a date meets a time

**Date:** 2026-12-23
**Phase:** [`1364`](../phases/1364-the-component-options-answer-their-own-patterns.md)

Ask ICU for the same three fields in two locales and the pattern it picks is not
a translation of one pattern but two different ones, padded differently. Ask it
for a date and a time together and the words between them depend on whether one
field is a name. Neither is derivable from the `dateStyle` patterns this engine
already had, which is why phase 1321 refused the component options outright
rather than interpolating them: 38 option sets over four locales is 152 answers,
and every one of them had to be read.

## The two shapes a field set can take

`{year: 'numeric', month: 'numeric', day: 'numeric'}` prints:

| locale | prints | `resolvedOptions()` |
| --- | --- | --- |
| `en-US` | `1/2/2026` | `numeric, numeric, numeric` |
| `en-GB` | `02/01/2026` | `numeric, 2-digit, 2-digit` |
| `fr-FR` | `02/01/2026` | `numeric, 2-digit, 2-digit` |
| `de-DE` | `2.1.2026` | `numeric, numeric, numeric` |

The caller asked for `numeric` everywhere, and two locales answer `2-digit`
because their pattern is `dd/MM/y`. `resolvedOptions` reports what the formatter
*prints*, not what was asked for — so a formatter is not obliged to answer the
width it was given, and a test written against the request alone would pass
while printing the wrong date.

## The era is not a field in these patterns

`{era: 'short', year: 'numeric'}` prints `2026 AD` in all four locales, and
`{era: 'short'}` alone prints `1/2/2026 AD` in English — the era after the
locale's default numeric date. But a French or German month and day put it
first:

| options | `en-US` | `fr-FR` | `de-DE` |
| --- | --- | --- | --- |
| `{era, year}` | `2026 AD` | `2026 ap. J.-C.` | `2026 n. Chr.` |
| `{era, month: 'numeric', day: 'numeric'}` | `1/2 AD` | `ap. J.-C. 02/01` | `n. Chr. 2.1.` |
| `{era, year, month: 'numeric', day: 'numeric'}` | `1/2/2026 AD` | `02/01/2026 ap. J.-C.` | `02.01.2026 n. Chr.` |

That last German row is the one that could not have been guessed: without an era
the German numeric date is `2.1.2026`, and the same fields with an era pad to
`02.01.2026`. Two fields change width because a third is present.

## A name changes the join

A date meets a time through a word — ` at `, ` à `, ` um ` or `, ` — and which
one depends on whether the *date* is textual, not on its style:

| options | `en-US` | `fr-FR` |
| --- | --- | --- |
| `{year, month: 'numeric', day, hour, minute}` | `1/2/2026, 3:04 AM` | `02/01/2026 03:04` |
| `{year, month: 'long', day, hour, minute}` | `January 2, 2026 at 3:04 AM` | `2 janvier 2026 à 03:04` |

So `{month: 'short'}` and `{month: 'numeric'}` are different field sets, not one
set with a different width, and the state that decides the join is a property of
the month name.

## The one row where seconds change an hour

A 24-hour clock pads its hour: `03:04`. Add seconds *and* a date and it does
not: `2 January 2026 at 3:04:05`, where `{hour, minute, second}` alone is
`03:04:05`. English is unaffected (it has no padding to lose), so this is the
one row of the 152 that a test written only in `en-US` cannot see.

## German has two sets of short names

`{month: 'short'}` answers `Jan` and `{weekday: 'short'}` answers `Fr`, but the
same names inside a date are `Jan.` and `Fr.` (`Fr., 2. Januar 2026`). CLDR
calls these the stand-alone and format names; the other three locales here have
one set, so a table of one set per locale is right for them and wrong for
German.

## What this finding does not claim

Not that these 152 answers are stable across ICU versions, nor that a fifth
locale follows any of the four. The table is a measurement of Node v22.22.3 with
its CLDR data, recorded row by row in
`tests/suites/1364-component-options-answer-their-own-patterns.cpp`, and a field
set it does not hold is a `RangeError` that names it rather than a guess.
