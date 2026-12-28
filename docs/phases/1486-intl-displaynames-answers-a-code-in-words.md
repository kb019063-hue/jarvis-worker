# `Intl.DisplayNames` answers a code in words

Phase 1486. The engine's `Intl` had a number formatter, a date formatter, a
list formatter, a plural selector and a collator. It had no
`Intl.DisplayNames`: a page that wanted to say `United Kingdom` for `GB`, or
`British Pound` for `GBP`, carried the words itself, and the constructor was
`undefined`.

Measured against Node v22.22.3, as every `Intl` phase here.

## What is here

- **Six types**: `language`, `region`, `script`, `currency`, `calendar` and
  `dateTimeField`, over `en-US`, `en-GB`, `fr-FR` and `de-DE`.
- **The three styles.** `long` and `short` are two sets of names. `narrow` is
  not a third: Node answers the long form for `language`, `script`, `currency`
  and `calendar`, the short one for `region` (`GB` is `UK`), and has its own
  three-word table for `dateTimeField` (`yr`, `mo`, `day of wk.`). The table
  carries the rows and the style is redirected per type, which is what ICU
  does.
- **`fallback`** `code` (the default) answering the code as written, and
  `none`.
- **`languageDisplay`** `dialect` (`British English`) and `standard`
  (`English (United Kingdom)`), the latter its own rows rather than a
  composition, because the region's own name is styled by the same style.
- **The codes as the table spells them**: a language subtag lowercased and a
  region subtag uppercased (`EN-gb` reads `en-GB`), a currency uppercased, and
  a region, a script and a keyword as written — ICU's own reading, measured
  (`of("us")` is `us`, `of("usd")` is `US Dollar`).
- **The errors**, in Node's sentences: `invalid_argument` for a missing
  `options` or `type` and for a code that is not that type's shape, `Value x
  out of range for Intl.DisplayNames options property type` (and `style`,
  `fallback`, `languageDisplay`), and `Constructor Intl.DisplayNames requires
  'new'`.

## The names are a table

544 rows, one per (type, style, locale, code), in
`src/js/BuiltinsIntl.cpp` — the same shape `ListFormat`'s separators and
`PluralRules`' rules take, because there is no algorithm that turns `de-DE`
into `Deutschland`. A code the table does not hold is answered as itself,
which is what `fallback: "code"` means; the two tables in
`tests/suites/1486-intl-displaynames-answers-a-code-in-words.cpp` are the
object's shape and answers (93 rows) and every row of the name table (544), so
a drift in any one of them fails the suite.

## Three rows do not agree, and they are named

1. **The receiver sentence.** Node writes `... called on incompatible receiver
   #<Object>`; this engine's stops at `receiver`. The `TypeError` is in the
   same places.
2. **`zh-Hans-CN` is not a locale here.** ICU carries it and Node answers it
   from `resolvedOptions().locale`; this engine has four locales and answers
   `en-US`. `supportedLocalesOf` answers the same way — a language family the
   engine has, and nothing more.

## What is still open

The rest of [`docs/tasks/1311-the-rest-of-intl.md`](../tasks/1311-the-rest-of-intl.md):
`RelativeTimeFormat`, `DurationFormat`, `Segmenter`'s `word` and `sentence`
granularities (its `grapheme` is phase 1442's), and ICU's full locale set.
