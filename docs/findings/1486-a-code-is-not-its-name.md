# A code is not its name

Finding 1486, of [phase 1486](1486-intl-displaynames-answers-a-code-in-words.md).

`Intl` grew one object at a time here, each time against Node: `NumberFormat`
in 1311, `DateTimeFormat` in 1321 and its components in 1364, `ListFormat` in
1384, `PluralRules` in 1391, the `toLocaleString` routing in 1400 and
`Collator` in 1427. `DisplayNames` was the one left whose whole body of
knowledge is *words*: `GB` is `United Kingdom`, `GBP` is `British Pound`,
`Cyrl` is `Cyrillic`, and in German `GB` is `Vereinigtes Königreich`.

There is no algorithm in that, and the phase did not pretend there was. What
it did do is find the four places where the words are not simply a dictionary:

- **`narrow` is a redirect, not a table.** ICU answers the *long* names for
  `language`, `script`, `currency` and `calendar` at `narrow`, the *short*
  names for `region`, and has its own for `dateTimeField` — `yr`, `mo`,
  `day of wk.` — which are neither. A fourth copy of 500 strings would have
  been wrong in the same way and four times as large.
- **`languageDisplay: "standard"` is not a composition.** `English (United
  Kingdom)` looks like the language name and the region name in brackets, and
  in `de-DE` it is `Englisch (Vereinigtes Königreich)` — but the short style
  writes `Englisch (GB)` and `UK English` in `en-GB`, so the bracket and its
  contents change with the style. Those are rows.
- **A code is not normalized the same way per type.** ICU lowercases a
  language subtag and uppercases its region (`EN-gb` is `en-GB`), uppercases a
  currency, and reads a region, a script and a keyword exactly as written —
  `of("us")` answers `us` and `of("usd")` answers `US Dollar`. Normalizing
  everything the same way passes every well-formed example and fails the
  lowercase ones.
- **`fallback: "code"` answers the string it was given**, not the normalized
  one, which is why `of("us")` is `us` rather than `US`.

The measurement is in
`tests/suites/1486-intl-displaynames-answers-a-code-in-words.cpp`: 93 rows for
the object and 544 for the table, every one Node's answer except the receiver
sentence and `zh-Hans-CN`, which are named in the header and in the phase doc.

What a later phase should know: the table is `constexpr`, so it costs nothing
at load, and `display_name_for` is a linear scan of 544 rows — fast enough for
the per-character use a page makes of it (a language picker asks 200 codes),
and the place to add a locale or a type is one row each. `Segmenter`'s
`word` and `sentence` granularities are the next piece of this row, and
nothing in this phase makes them harder.
