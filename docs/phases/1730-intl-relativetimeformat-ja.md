# Phase 1730: `Intl.RelativeTimeFormat` for Japanese

ROADMAP.md row 10 (Unicode / `Intl`);
[task: the rest of `Intl`](../tasks/1311-the-rest-of-intl.md);
[finding 1730](../findings/1730-japanese-relative-time-had-no-words.md).

## This pull request does not touch ROADMAP.md

Row 10 is one line, and every `Intl` phase adds its sentence to it: #1677 (in
the same lot, the `BestAvailableLocale` work) adds one beside where this
one would go, so a pull request that edits the row conflicts in the lot with
the members before it — `plan` measured `CONFLICT #1730 ... ROADMAP.md` after
#1728 at 06:41 UTC on 31 December 2026. #1681 mended the same kind of
collision the same way (its sentence gone rather than rebased, the row named
in its phase). So this pull request leaves `ROADMAP.md` as `main` has it:
row 10 is named here and in the task file, and the sentence phase 1682 had
added to it (#1682's own `ROADMAP.md` hunk) is not re-applied. `main`'s row
10 still says `ja` is open; the task file, the phase and the finding carry
the change.

## What was wrong

`Intl.RelativeTimeFormat` accepted `en`, `en-US`, `en-GB`, `de`, `de-DE`,
`fr` and `fr-FR`, but refused `ja` and `ja-JP` with a `RangeError`. The task
file named Japanese as the locale left open after French.

## This is a re-land

The same change merged on 30 December 2026 at 04:33 UTC as pull request #1682
(head `85af719`, commit `81db5346a`). It was carried out of `main` the same
day by `3cd387b45`, the revert of the #1691 merge that restored the tree of
`74a938c` and with it removed all seventeen pull requests of that lot —
[finding 1722](../findings/1722-the-revert-took-the-pages-with-it.md) records
what such a revert takes and why every check stayed green. This pull request
re-adds the same work under its own number, as
[phase 1722](../phases/1722-the-canvas-corpus-restored-and-extended.md) did
for its reverted pages; the diff against `main` is the one #1682 had, with
every `1682` renamed to `1730`.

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

- `tests/computed/1730-relativetimeformat-ja.{html,js}` is a 1,642-line
  oracle; Node v22.22.3 and Chromium 158 agree on every line. Baseline
  differs on 1,633 lines; the candidate mends 1,633 with zero LOST.
- `tests/suites/1730-intl-relativetimeformat-ja.cpp` pins every unit, style,
  auto word, rounding edge, parts literal, locale tag and the English,
  German and French controls. The English, en-GB, German and French suites
  now assert that Japanese is accepted and that an unbuilt locale (`zh`)
  still throws.
- `make -j2 suite SUITE=tests/suites/1730-intl-relativetimeformat-ja.cpp`
  passes, and so do the four older RelativeTimeFormat suites (1507, 1568,
  1600, 1628).
- The targeted ASan/UBSan suites pass for 1730, 1507 and 1628
  (`make -j2 asan-suite SUITE=tests/suites/1730-intl-relativetimeformat-ja.cpp
  SUITE_FILES=tests/suites/1730-intl-relativetimeformat-ja.cpp`, the
  `SUITE_FILES` restriction because the 3.9 GB sandbox cannot hold the
  monolithic sanitizer test file).
- The full unit set passed as two sequential stretches on head `eedebc2`
  (the re-land, 31 December 2026): 1,432 engine suites and 114 cross-origin
  checks (#1682 measured 1,422 on its own base the day before). On the head
  merged with `main` `9401931` this sandbox (2 cores, 3,939 MB) could not
  finish the stretches — under CPU contention one timing-budget suite
  (`getcomputedstyle_with_many_container_rules`) read 212 ms of 200 allowed
  and passes alone at 6.9 ms of 300, and a second idle run was killed at
  3,753 MB — so the merged head's unit evidence is CI's "Build & unit tests"
  job passing on it, and the engine suites this phase touches re-run green
  there (1730 and 1507, 1568, 1600, 1628 pass; the oracle differs from Node
  on 0 of 1,642 lines).
- Conformance: DOM trees 1,973/1,973, JS 1,202/1,203 (the existing
  `iteration.dat` failure), DOM 678/678, URL 1,188/1,188, XML 1,718/1,718;
  WPT 19,863/20,837 with zero unlisted failures. Four HTML differentials
  have zero differences; the XML differential has zero DIFFER across 4,000
  documents and the round trip 3,000/3,000. `make fuzz` passes: 400 parser
  mutations, 400 pipeline runs, 600 XML mutations, 2,400 media cases, 5,009
  colour inputs, 2,000 Brotli mutations and 207 network cases, zero findings.

Run:

```sh
node tests/computed/1730-relativetimeformat-ja.js
make -j2 suite SUITE=tests/suites/1730-intl-relativetimeformat-ja.cpp
WATCH_STATE="$PWD/build/1730-watch" TRY_LOT="$PWD/build/litebird" \
  bash tools/watch/try.sh tests/computed/1730-relativetimeformat-ja
```

## Still open

`Intl.RelativeTimeFormat.supportedLocalesOf`; other locale tags and the rest
of `Intl` stay open in the task file.
