# Phase 1682: `Intl.RelativeTimeFormat` for Japanese

ROADMAP.md row 10 (Unicode / `Intl`);
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1682](../findings/1682-japanese-relative-time-had-no-words.md).

## What was wrong

`Intl.RelativeTimeFormat` accepted `en`, `en-US`, `en-GB`, `de`, `de-DE`,
`fr` and `fr-FR`, but refused `ja` and `ja-JP` with a `RangeError`. The task
file named Japanese as the locale left open after French.

## What changed

`src/js/BuiltinsIntl.cpp` accepts `ja` and `ja-JP` as exact tags and keeps
each in `resolvedOptions`. One set of unit words (`秒`, `分`, `時間`, `日`,
`週間`, `か月`, `四半期`, `年`) serves all three styles; `long` and `short`
join the number and the unit with an ASCII space and the suffix `前` (past)
or `後` (future), and `narrow` drops that space. The auto words are `今`,
`1 分以内`, `1 時間以内`, `一昨日`, `昨日`, `今日`, `明日`, `明後日`,
`先週`/`今週`/`来週`, `先月`/`今月`/`来月`,
`前四半期`/`今四半期`/`翌四半期` and `昨年`/`今年`/`来年`; `second`,
`minute` and `hour` only answer a word at zero (and minute/hour keep the
space in every style), while a day at ±2 answers its word. Japanese shares
French's general shortest decimal expansion, so large magnitudes print
`1,000,000,000,000,000,100` rather than a binary tail. English, German and
French behavior is unchanged. `Intl.RelativeTimeFormat.supportedLocalesOf`
and other locales remain outside this phase.

## Verification

- `tests/computed/1682-relativetimeformat-ja.{html,js}` is a 1,642-line
  oracle; Node v22.22.3 and Chromium 158 agree on every line. Baseline
  differs on 1,633 lines; the candidate mends 1,633 with zero LOST.
- `tests/suites/1682-intl-relativetimeformat-ja.cpp` pins every unit, style,
  auto word, rounding edge, parts literal, locale tag and the English,
  German and French controls. The English, en-GB, German and French suites
  now assert that Japanese is accepted and that an unbuilt locale (`zh`)
  still throws.
- `make -j2 suite SUITE=tests/suites/1682-intl-relativetimeformat-ja.cpp`
  passes, and so do the four older RelativeTimeFormat suites (1507, 1568,
  1600, 1628).
- The targeted ASan/UBSan suites pass for 1682, 1507 and 1628
  (`make -j2 asan-suite SUITE=tests/suites/1682-intl-relativetimeformat-ja.cpp
  SUITE_FILES=tests/suites/1682-intl-relativetimeformat-ja.cpp`, the
  `SUITE_FILES` restriction because the 3.9 GB sandbox cannot hold the
  monolithic sanitizer test file).
- The full unit set passes as two sequential stretches: 1,422 engine suites
  and 114 cross-origin checks.
- Conformance: DOM trees 1,973/1,973, JS 1,202/1,203 (the existing
  `iteration.dat` failure), DOM 678/678, URL 1,188/1,188, XML 1,718/1,718;
  WPT 19,863/20,837 with zero unlisted failures. Four HTML differentials
  have zero differences; the XML differential has zero DIFFER across 4,000
  documents and the round trip 3,000/3,000. `make fuzz` passes: 400 parser
  mutations, 400 pipeline runs, 600 XML mutations, 2,400 media cases, 5,009
  colour inputs, 2,000 Brotli mutations and 207 network cases, zero findings.

Run:

```sh
node tests/computed/1682-relativetimeformat-ja.js
make -j2 suite SUITE=tests/suites/1682-intl-relativetimeformat-ja.cpp
WATCH_STATE="$PWD/build/1682-watch" TRY_LOT="$PWD/build/litebird" \
  bash tools/watch/try.sh tests/computed/1682-relativetimeformat-ja
```

## Still open

`Intl.RelativeTimeFormat.supportedLocalesOf`; other locale tags and the rest
of `Intl` stay open in the task file.
