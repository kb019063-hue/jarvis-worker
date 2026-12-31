# Phase 1568: `Intl.RelativeTimeFormat` for `en-GB`

ROADMAP.md row 10 (Unicode / `Intl`);
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1568](../findings/1568-intl-relativetimeformat-en-gb.md).

## What changed

- `src/js/BuiltinsIntl.cpp`: `Intl.RelativeTimeFormat` accepts `en-GB` as a
  locale, alongside `en` and `en-US`.
  - `short` and `narrow` use British abbreviations with no periods (`2 sec ago`,
    `last wk`), and `narrow` is the same as `short` with a space after the number.
    `en-US` `narrow` writes `2s ago`, with no space.
  - `long` is shared with `en-US`.
  - The `auto` words for quarters keep their period (`last qtr.`), as Node writes them.
- `tests/suites/1507-intl-relativetimeformat.cpp`: the assertion that `en-GB` is
  refused is now `fr`, since `en-GB` is built here. `de` and `fr` stay refused.
- `tests/suites/1568-intl-relativetimeformat-en-gb.cpp`: 1,104 `format` answers
  and 240 `formatToParts` answers for `en-GB`, read from Node v22.22.3, and the
  resolved options.

## Verification

- Against Node v22.22.3: 2,594 lines of `en-GB` format, formatToParts and
  resolvedOptions identical.
- The suite runs on the engine and prints `ok`. Under Node only the refusals of
  `de` and `fr` fail, which is the intended difference.

## Not done

`de`, `fr`, and `supportedLocalesOf`. Row 10 stays open.
