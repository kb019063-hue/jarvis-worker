# Finding 1391: the operands are the number as it is printed

**Date:** 2026-12-23
**Phase:** [`1391`](../phases/1391-intl-pluralrules-answers-a-numbers-category.md)

`Intl.PluralRules` does not ask "is this number one?". It asks it of the
*printed* number: the operands a rule is evaluated over are the digits a page
would see — the value rounded to `maximumFractionDigits` and padded to
`minimumFractionDigits`. Two consequences follow, and neither is obvious from
the API's shape.

## A pad moves a category

```js
new Intl.PluralRules('en-US').select(1)                                   // 'one'
new Intl.PluralRules('en-US', { minimumFractionDigits: 1 }).select(1)     // 'other'
```

English's rule is "one and no fraction digits" — and `1` printed at one
fraction digit is `1.0`, which has one. The same rule answers `other` for `1.0`
while `String(1) === "1"`, so a caller who computes the category from the
number rather than from the text the page shows gets the wrong sentence. It is
also why `selectRange` and `select` can disagree about the same value when the
formatter's digit options differ.

## French counts the integer part, not the number

```js
new Intl.PluralRules('fr-FR').select(0)     // 'one'
new Intl.PluralRules('fr-FR').select(0.5)   // 'one'
new Intl.PluralRules('fr-FR').select(1.5)   // 'one'
new Intl.PluralRules('fr-FR').select(2)     // 'other'
```

French cardinal `one` is "the integer part is 0 or 1", which is why 0.5 is
`one` — and it is the reason the rule cannot be evaluated on the number alone.
`1000000` is `many` and `1000000.5` is not: `many` wants no fraction digits.

## ICU stops at eighteen digits

Past `10^18`, ICU's fixed decimal runs out of digits and its answers stop
following its own rules:

| number | `fr-FR` in Node 22 | CLDR's operands |
| --- | --- | --- |
| `1e17` | `many` | `many` |
| `1e18` | `one` | `many` |
| `1.5e18` | `many` | `many` |
| `2e18` | `one` | `many` |
| `1.23e20` | `other` | `other` |

An engine that wants to agree with Chromium has to reproduce the approximation
as well as the rule; this one answers the rule and says so. Below `10^18` —
where every integer a `Number` can hold exactly lives — the two agree on all
280 rows, which is what the suite pins.

## What this finding does not claim

Not that the four locales' rules cover CLDR: a fifth locale is a table this
engine has not measured. Not that `resolvedOptions().pluralCategories` has an
order worth matching — ICU's is its enumeration's, so the suite compares the
set. And not that the six rounding options are unimplementable: they are
unimplemented, and refused by name rather than ignored.
