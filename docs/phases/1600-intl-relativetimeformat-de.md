# Phase 1600: `Intl.RelativeTimeFormat` for `de` and `de-DE`

ROADMAP.md row 10 (Unicode / `Intl`);
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1600](../findings/1600-intl-relativetimeformat-de-is-its-own-grammar.md).

## What changed

- `src/js/BuiltinsIntl.cpp`: `Intl.RelativeTimeFormat` accepts `de` and `de-DE`.
  - The pattern puts the word first: `vor 2 Tagen`, `in 2 Tagen`, and nothing after
    the unit.
  - Unit forms follow German: `Tag`/`Tagen`, `Quartal`/`Quartalen`, and short
    `Sek.`, `Min.`, `Std.`, `Quart.`; narrow `s`, `m`, `Wo.`, `Q`.
  - The auto words follow German: `jetzt`, `in dieser Minute`, `vorgestern`,
    `gestern`, `heute`, `morgen`, `übermorgen`, `letzte Woche`, `nächsten Monat`, and so on.
    The day words reach two days either side; the other units reach one.
  - Numbers use German separators: `1.234,5`.
  - Past short plural and narrow singular `Monat` put a no-break space before the unit,
    as CLDR does.
- The auto word is chosen by `floor(|v| * 100 + 0.5)`, which replaces the earlier
  17-digit rule. It matches Node on 20,000 values in both `en` and `de`
  ([finding](../findings/1600-intl-relativetimeformat-de-is-its-own-grammar.md)).
- `tests/suites/1507-intl-relativetimeformat.cpp` and
  `tests/suites/1568-intl-relativetimeformat-en-gb.cpp`: their assertion that `de` is
  refused is now `ja`, since `de` is built here.
- `tests/suites/1600-intl-relativetimeformat-de.cpp`: 960 `format` answers and 288
  `formatToParts` answers, read from Node v22.22.3, and the resolved options.

## Verification

- Against Node v22.22.3: 6,530 lines of `de` format, formatToParts and resolvedOptions
  identical; 101,760 lines of a seeded random matrix in both `de` and `de-DE`, identical.
- The `en-US` and `en-GB` matrices are unchanged: 0 differences.
- The suite prints `ok` on the engine. Node fails only the refusals of `ja` and `fr`,
  which it answers.

## Not done

`ja`, `fr`, and `supportedLocalesOf`. Row 10 stays open.
