# Phase 1321: `Intl.DateTimeFormat` answers a date the way the browser does

Row: this phase continues [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md);
[finding 1321](../findings/1321-the-date-a-page-had-to-assemble-itself.md).

## What was wrong

`Intl.DateTimeFormat` did not exist. Phase 1311 built the `Intl` object and one
constructor on it, so a page could ask for `1,234.5` and get it, and a page that
asked for **a date** — `new Intl.DateTimeFormat('fr-FR', { dateStyle: 'long' })
.format(now)` — still threw `TypeError` on the property read.

That gap does not look like a gap from inside the engine, because the engine
does print dates: `Date.prototype.toString`, `toDateString`, `toUTCString` and
`toISOString` all existed and all answer. What they answer is English and
machine-shaped. A page that wanted `2 janvier 2026` or `Freitag, 2. Januar 2026`
had exactly one door before this phase: `getFullYear()`, `getMonth()` and its
own array of month names — twelve strings, in one language, in every page that
ever needed one. That is the work the browser is supposed to do.

## What changed

`src/js/BuiltinsIntl.cpp` grows by 464 lines, next to the `NumberFormat` that
phase 1311 put there, and adds `Intl.DateTimeFormat` with:

- `dateStyle` and `timeStyle`, each `full | long | medium | short`, either one
  alone or both together;
- `timeZone`, bounded to `UTC` and the process's own zone;
- `formatToParts`, answering the standard's `{ type, value }` list;
- `format` as the standard's **getter**, so a detached `const f = f.format`
  keeps answering and reading it off a stranger throws `TypeError`;
- `resolvedOptions()` and `Intl.DateTimeFormat.supportedLocalesOf()`.

The four locale pattern sets are data, in the same table style as
`NumberFormat`'s, and were read out of Node v22.22.3 one format at a time:

| locale | full | long | medium | short | default (no options) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `en-US` | `Friday, January 2, 2026` | `January 2, 2026` | `Jan 2, 2026` | `1/2/26` | `1/2/2026` |
| `en-GB` | `Friday, 2 January 2026` | `2 January 2026` | `2 Jan 2026` | `02/01/2026` | `02/01/2026` |
| `fr-FR` | `vendredi 2 janvier 2026` | `2 janvier 2026` | `2 janv. 2026` | `02/01/2026` | `02/01/2026` |
| `de-DE` | `Freitag, 2. Januar 2026` | `2. Januar 2026` | `02.01.2026` | `02.01.26` | `2.1.2026` |

and the times, in each locale's own clock:

| locale | full | long | medium | short |
| :--- | :--- | :--- | :--- | :--- |
| `en-US` | `3:04:05 AM Coordinated Universal Time` | `3:04:05 AM UTC` | `3:04:05 AM` | `3:04 AM` |
| `en-GB` | `03:04:05 Coordinated Universal Time` | `03:04:05 UTC` | `03:04:05` | `03:04` |
| `fr-FR` | `03:04:05 temps universel coordonné` | `03:04:05 UTC` | `03:04:05` | `03:04` |
| `de-DE` | `03:04:05 Koordinierte Weltzeit` | `03:04:05 UTC` | `03:04:05` | `03:04` |

Two things in those tables are worth naming, because a pattern table typed from
memory gets both wrong:

- **A German default is `2.1.2026`, not `02.01.2026`.** The default pattern
  prints one-digit day and month; the German `short` and `medium` patterns
  zero-pad them. They are different patterns, not the same one at two lengths.
- **The join between a date and a time is not always `, `, and not one string
  per locale either.** It belongs to the *date* width: ` at ` after a long or
  full English date, ` à ` for `fr-FR`, ` um ` for `de-DE`, and `, ` after a
  medium one — so `Friday, January 2, 2026 at 3:04:05 AM UTC` but
  `Jan 2, 2026, 3:04 AM`. Then `fr-FR` breaks the pattern: its medium date
  joins with `, ` (`2 janv. 2026, 03:04`) and its short date with a **bare
  space** (`02/01/2026 03:04`), where every other locale's short date uses
  `, `. The table therefore carries three joins, and the suite walks all
  sixteen date-and-time width pairs in all four locales rather than the four
  the first pass had measured.

The renderer is a bounded CLDR subset — `y yy M MM MMM MMMM d dd EEEE H HH h hh
m mm s ss a Z ZZZZ`, with `'`-quoting — and it emits the same parts the string
is assembled from, so `formatToParts` and `format` cannot disagree: the suite
checks that the parts joined back together are the `format` answer.

## What it deliberately does not do

Each of these throws rather than guesses, which is the decision this phase
makes most often:

- **Component options** (`weekday`, `year`, `month`, `day`, `hour`, `minute`,
  `second`, `timeZoneName`, …) raise a `RangeError` that names the option and
  points here. Answering `{ year: 'numeric' }` with the locale's `dateStyle`
  would print a date the page did not ask for; CLDR's field-combination
  patterns are a phase of their own. Node raises the same error when a
  component option is mixed with `dateStyle`/`timeStyle`.
- **`hour12`** is accepted only when it agrees with the locale's clock; asking
  `en-US` for `hour12: false` is a `RangeError`, and so is `en-GB` for `true`.
  The pattern table has one clock per locale.
- **Time zones other than `UTC`** — and the process zone — are a `RangeError`.
  `America/New_York` needs the IANA database (offset rules per zone and per
  date), which this engine does not carry; a wrong offset is a wrong date.
- No other calendars (`buddhist`, `japanese`, `islamic`), no `formatRange` /
  `formatRangeToParts`, no locale beyond the four.

## What the trial against the browser found

The landing session's trial of the first green head against Chromium 158 agreed
on all 102 of its formatted strings and found three places where the *shape* of
the answers still differed from the browser. All three are mended here, each
with an assertion that would have caught it:

- **No argument means now.** `format()`, `format(undefined)`,
  `formatToParts()` and `formatToParts(undefined)` threw
  `RangeError: Invalid time value`, because `undefined` converted to `NaN` and
  `NaN` is out of range. ECMA-402 §11.5.4 step 3 substitutes `Date.now()`, and
  so does this now.
- **`formatToParts` and `supportedLocalesOf` are arrays.** They were plain
  objects wearing `Array.prototype`, so `Array.isArray` was `false` and
  `JSON.stringify` emitted `{"0":…,"length":…}`. They come from
  `JsValue::make_array` now — and so do `Intl.getCanonicalLocales` and
  `Intl.NumberFormat.supportedLocalesOf`, which phase 1311 had built the same
  way.
- **`resolvedOptions()` names the clock** when there is a time on the
  formatter: `hourCycle` (`h12`/`h23`) and `hour12`, as the browser answers,
  between `timeZone` and `timeStyle`.

## What it was measured with

- `tests/suites/1321-intl-datetimeformat.cpp`: a matrix of **144 strings** —
  four locales × (four `dateStyle`s, four `timeStyle`s, three joined forms, one
  default) × three dates (a Friday in January, a Thursday afternoon in July, a
  Thursday evening in December) — plus **64 more** for every `dateStyle`
  against every `timeStyle` in every locale, every one read out of **Node
  v22.22.3**, plus forty-odd assertions on `formatToParts`, `resolvedOptions`,
  `supportedLocalesOf`, the detached getter, the process zone and each error
  above. `make suite SUITE=intl_datetimeformat_answers_the_four_locale_patterns`
  **passes**, and on a tree without this phase it fails on its first row,
  because `Intl.DateTimeFormat` is `undefined`.
- The whole unit suite: **1160 of 1160** suites pass, one more than the 1159 on
  `main` (the run needs `ulimit -s 65536` on this sandbox: suite 901 walks ten
  thousand frames, and the default 8 MB stack is below it — unrelated to this
  phase, and it passes alone under a raised limit).
- The corpora, re-run on this tree: HTML tree construction **1973/1973**, DOM
  **678/678**, URL **1188/1188**, WPT **9570/9824** — every one the number
  phase 1311 recorded — and JavaScript **1152/1158** against the 1154/1158 in
  `docs/metrics.json`, the difference being two cases that **time out** rather
  than answer (the Proxy, `Symbol.iterator` and BigInt gaps), which time out
  differently on two runs of the same binary. Reftests: **367 of 502 pairs
  agree**, the 135 disagreements being CSS pairs the pinned manifest already
  lists. `test262` was not re-run here (47,967 cases, CI's lane); no directory
  this repository vendored from it contains `Intl`.

  That is the honest measure of this phase: no corpus this repository vendors
  prints a localized date, so the score could not move. See finding 1321.
- The engine was built `-O0` (`CXXFLAGS="-std=c++20 -O0 -Iinclude -MMD -MP"`);
  the `-O2` default does not finish a full build in a working session on this
  sandbox's two cores.
