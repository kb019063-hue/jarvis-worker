# Finding 1628: French relative time had no patterns

## Wrong

`Intl.RelativeTimeFormat` had English and German patterns but explicitly
refused `fr` and `fr-FR`. The existing generic number path could not produce
French grouping (U+202F), decimal commas, short-style unit spacing (U+00A0),
French plural forms, or the narrow style's separate `+`/`-` literals.

## Change

[Phase 1628](../phases/1628-intl-relativetimeformat-fr.md) adds French locale
acceptance and unit/auto-word tables for all eight units. It keeps the shared
rounding and argument conversion, localizes number parts, and selects the
singular form for rounded integer parts 0 and 1, plus ICU's observed 18-digit
trailing-zero boundary. The general shortest decimal form avoids binary tails:
`1e18+128` prints `…100`. The `fr` and `fr-FR` tags remain distinct in
`resolvedOptions`, as Node and Chromium report them.

## Evidence

Run `node tests/computed/1628-relativetimeformat-fr.js` (1,196 lines), or
`TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1628-relativetimeformat-fr`
with a baseline at `$WATCH_STATE/pm/litebird`: Chromium 158 agrees with Node;
1,193 baseline differences are mended, with zero LOST. The oracle checks
format, `formatToParts`, locale tags and unchanged English/German controls.
The native suite pins exact French strings and parts, including `aujourd’hui`,
`l’an dernier`, narrow `-0`, `1 234,5`, and the 18-digit plural edge.

## Still open

Japanese, other French region tags and `supportedLocalesOf` remain outside this
finding; no general locale negotiation is claimed.
