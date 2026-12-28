# Finding 1321: the date a page had to assemble itself

**Date:** 2026-12-21
**Phase:** [`1321`](../phases/1321-intl-datetimeformat-answers-a-date-the-way-the-browser-does.md)

`Intl.DateTimeFormat` did not exist. `Intl` itself arrived one phase earlier
(1311) with `NumberFormat` on it, so the object was there and the constructor a
date line needs was not: `new Intl.DateTimeFormat('fr-FR').format(now)` was a
`TypeError` on the property read, and the same page that could ask for `1 234,5`
could not ask for `2 janvier 2026`.

## Why the engine did not look like it had a gap

This is the part worth writing down. The engine prints dates. `toString`,
`toDateString`, `toISOString` and `toUTCString` all existed and all answer, so
a spot check that formats a date shows a date coming out. What comes out is
English and machine-shaped, and the only way to see the difference is to ask
for a *locale* — which is precisely the name that was missing. A page with a
date line therefore did one of two things: it printed `Fri Jan 02 2026`-shaped
text and looked wrong in four languages, or it carried its own
`['January','February',…]` array and a `d + ' ' + months[m] + ' ' + y`
expression, in one language, hand-assembled, forever. That array is the work
`Intl.DateTimeFormat` exists to remove, and before this phase every page in
this engine still carried it.

## What nothing in the tree could see

No corpus this repository vendors prints a localized date:

- **test262**: `intl402` is a separate suite that is not vendored here, and
  ECMA-262 itself has no localized date formatting. Failing count unchanged.
- **The DOM corpus** records the DOM tree and its API answers, not the text a
  browser puts in a `<time>` element.
- **The WPT directories vendored** (`dom/nodes`, `domparsing`, `encoding`,
  the flexbox/grid and CSSOM sets) do not format a date for a locale.
- **The reftests** are font-independent and print no dates.

So the scoreboards could not move for this phase, and they did not: see the
phase doc. The honest measure is a page that printed `Friday, January 2, 2026`
where the browser printed `vendredi 2 janvier 2026`, and no longer does.

## What was measured, and two answers a typed table gets wrong

Every string in the suite was read out of **Node v22.22.3** (ICU with CLDR
data), one format at a time, and the two matrices hold 208 of them. Two are
worth naming, because both are the sort of detail a pattern table written from
memory gets silently wrong:

- **A German default is `2.1.2026`.** The German `short` style is
  `02.01.26` and `medium` is `02.01.2026`; a formatter with *no options at
  all* prints one-digit day and month. It is a different pattern, not a
  shorter spelling of `medium`, and this suite holds all three.
- **The join between a date and a time belongs to the date width, and French
  short dates break it.** Long and full dates join with ` at ` / ` à ` / ` um `;
  medium dates with `, `; and `fr-FR` short dates with a **bare space**
  (`02/01/2026 03:04`) where every other locale in the table uses `, `. The
  first pass measured three joined forms and inferred a rule from them; writing
  all sixteen width pairs down showed the rule was wrong for one of them.

## What the browser trial added

The formatted strings agreed with Chromium on the first trial; the **shapes**
did not, in three places a string comparison cannot see: `format()` with no
argument threw where the browser substitutes `Date.now()`, `formatToParts`
returned an object that only wore `Array.prototype` (`Array.isArray` false,
`JSON.stringify` emitting an object), and `resolvedOptions()` left out
`hour12`/`hourCycle` when a time was set. Two of the three are the same mistake
in different places — building an array by hand — and the engine's own
`NumberFormat` had it too, which is why the mends in the phase doc cover both
constructors.

## What this finding does not claim

That `Intl` is done, or that this engine can format a date the way a browser
on a user's machine would. What it cannot do yet:

- **Any time zone but `UTC` and the process's own.** A page that asks for
  `America/New_York` gets a `RangeError`, where the browser answers the date in
  New York. That needs the IANA zone database, which is not in the tree.
- **Component options** — `{ weekday: 'long' }`, `{ year: 'numeric', month:
  'long' }` — are a `RangeError` that names the option. CLDR's field
  combinations are a phase of their own, and a guessed answer is a wrong date.
- **`hour12` against the locale's clock**, a second calendar, `formatRange`,
  and any locale beyond the four in the table.

All of it is open in
[`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md).
