# `Intl.Collator` compares the way its options say

Phase 1427. The engine has had a UCA 17.0 root collation since
[Phase 60](60-architecture-unicode-17-0-string-normalization-full.md), reached through
`String.prototype.localeCompare`. It had no `Intl.Collator`: a page that
wanted a collator to hand to `Array.prototype.sort` got a `TypeError` about an
undefined constructor, and the five options that decide a comparison —
`sensitivity`, `numeric`, `caseFirst`, `ignorePunctuation`, `usage` — had no
object to be written on.

Measured against Node v22.22.3. 171 rows in one table, 26 in the other, every
one the oracle's answer but the three rows
[the finding](1427-the-collation-was-there-and-the-object-was-not.md) names.
They are in `tests/suites/1427-intl-collator-compares-the-way-its-options-say.cpp`.

## What is here

- **The constructor**, callable with and without `new`, `.length` 0, `.name`
  `"Collator"`, `[object Intl.Collator]` on the instances and on the prototype,
  the prototype's own properties in Node's order (`constructor`,
  `resolvedOptions`, `compare`), and `supportedLocalesOf` over the four
  locales' language families.
- **`compare`** as the accessor ECMA-402 makes it: reading it answers a
  function of two arguments (`length` 2, the empty `name`) that reads both
  ends before either is compared, so a `Symbol` at the second argument is a
  `TypeError` even where the first already decided, and that `sort` accepts
  directly.
- **The five options.** `sensitivity` in its four modes (`base` ignores the
  accent and the case, `accent` keeps the accent and drops the case, `case`
  the other way round, `variant` keeps both); `numeric`, so `a2` sorts before
  `a10`; `caseFirst` `upper`/`lower`/`false`; `ignorePunctuation`, so `-a` and
  `a` compare equal; `usage` `sort`/`search`, recorded and answered but not a
  second comparison, which is what Node answers too (`usage: "search"` with no
  other option keeps sensitivity `variant`).
- **The tag's keywords**, read as ICU reads them: `-u-kf-upper` sets
  `caseFirst`, `-u-kn` sets `numeric`, and both are kept in the resolved
  locale (`en-u-kf-upper`, `en-u-kn`). `-u-ks-` is ignored, as Node ignores
  it — `en-US-u-ks-level1` resolves to sensitivity `variant` there.
- **`resolvedOptions`** in Node's order: `locale`, `usage`, `sensitivity`,
  `ignorePunctuation`, `collation`, `numeric`, `caseFirst`.
- **The errors**, in Node's sentences: `Value x out of range for Intl.Collator
  options property usage` (and `sensitivity`, `caseFirst`, `localeMatcher`),
  `Incorrect locale information provided` for a tag that is not one, and
  `Intl.Collator called on null or undefined` for a `null` options argument —
  while every other primitive is wrapped, so `new Intl.Collator('en', true)`
  is a collator with the defaults.

## The locale a collator answers

Node v22.22.3 answers `en-US` for that tag and the bare language for the other
three — `en-GB` is `en`, `fr-FR` is `fr`, `de-DE` is `de` — and that is what
this engine answers, with the kept `-u-` keywords appended. It is not the rule
the other `Intl` objects here follow: `Intl.ListFormat` keeps all four tags
whole and `Intl.PluralRules` answers the language for all four, because that is
what Node answers for each of those services. The data, not a preference,
decides.

## Three rows do not agree, and they are named

1. **The receiver sentence.** Node writes `... called on incompatible receiver
   #<Collator>`, and says `Method get` for the accessor; this engine's stops at
   `receiver`. The `TypeError` is the same one, in the same places.
2. **`-u-co-phonebk` is refused by name.** Node echoes the keyword and never
   applies it — `resolvedOptions().collation` is `default` there. This engine
   carries the root collation and no tailoring, so it says so: `RangeError:
   Unicode collation phonebk is not supported: this engine carries the root
   collation`. A `co` keyword is the one thing here a reader must not take for
   supported.
3. **One habit of the neighbouring constructors** shows through: a `compare`
   read answers a fresh function each time (Node caches one, so
   `c.compare === c.compare` is `true` there and `false` here — `format` on
   `Intl.NumberFormat` behaves the same way here). The other row this phase
   first recorded — a primitive `locales` argument read as an invalid tag —
   was [Phase 1400](../phases/1400-tolocalestring-routes-through-intl.md)'s to
   fix, and it did: `new Intl.Collator(5)` answers `en-US` here as it does in
   Node, and this phase merged onto it.

## What is still open

The rest of [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md):
`Segmenter`, `DisplayNames`, `RelativeTimeFormat`, `DurationFormat`, and the
locale negotiation beyond an exact language match — `en-CA` and `de-AT` are
supported locales to ICU and language-family matches here, and ICU's
tailorings (`-u-co-*`) are what the `RangeError` above stands in place of.
