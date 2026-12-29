# Finding 1568: `en-GB` writes its abbreviations differently from `en-US`

**Date:** 2026-12-28
**Phase:** [`1568`](../phases/1568-intl-relativetimeformat-en-gb.md)

`Intl.RelativeTimeFormat` built `en` and `en-US` only (phase 1507), and refused
`en-GB`. Against Node v22.22.3, `en-GB` differs from `en-US` in 225 of the 384
values in the first probe, almost all in the short and narrow styles.

## What Node writes

- Short and narrow use `sec`, `min`, `hr`, `wk`, `mo`, `qtr`, `yr`, with no
  periods. `en-US` writes `sec.`, `wk.` and so on.
- `narrow` is identical to `short` in `en-GB`. In `en-US`, `narrow` writes
  `2s ago` with no space.
- The `auto` words follow the same pattern, but the quarter keeps its period:
  `last wk`, `last mo`, `last yr`, and `last qtr.`.
- `long` and the `auto` words for day, hour and minute are the same as `en-US`.

Node's answers for `en-GB` are the expected values in the suite; after these
rules the probe differences went to zero.

## Still open

`de`, `fr`, and `supportedLocalesOf`.
