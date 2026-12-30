# Finding 1682: Japanese relative time had no words

## Wrong

`Intl.RelativeTimeFormat` had English, German and French patterns but
explicitly refused `ja` and `ja-JP`. The generic English path could not
produce Japanese unit words, the `前`/`後` suffixes, the narrow style's
missing space, or the Japanese auto words (`今`, `1 分以内`,
`一昨日`, `先週`, `前四半期`, `今年`).

## Change

[Phase 1682](../phases/1682-intl-relativetimeformat-ja.md) adds Japanese
locale acceptance, one unit-word table for all three styles, the auto-word
table and the Japanese number pattern. Japanese shares the general shortest
decimal expansion French uses, so large magnitudes print ICU's rounded
decimal rather than a binary tail. `ja` and `ja-JP` stay distinct in
`resolvedOptions`.

## Evidence

Run `node tests/computed/1682-relativetimeformat-ja.js` (1,642 lines), or
`WATCH_STATE="$PWD/build/1682-watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1682-relativetimeformat-ja`
with a baseline at `$WATCH_STATE/pm/litebird`: Chromium 158 agrees with Node;
1,633 baseline differences are mended, with zero LOST. The native suite pins
exact Japanese strings and parts, including `1 分以内`, `一昨日`, narrow
`0日前`, `1,234.5 秒前` and the 18-digit grouping edge.

## Still open

`Intl.RelativeTimeFormat.supportedLocalesOf`, other locales, and the rest of
`Intl` listed in the task file.
