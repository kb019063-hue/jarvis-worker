# Finding 1730: Japanese relative time had no words

## Wrong

`Intl.RelativeTimeFormat` had English, German and French patterns but
explicitly refused `ja` and `ja-JP`. The generic English path could not
produce Japanese unit words, the `前`/`後` suffixes, the narrow style's
missing space, or the Japanese auto words (`今`, `1 分以内`,
`一昨日`, `先週`, `前四半期`, `今年`).

## Change

[Phase 1730](../phases/1730-intl-relativetimeformat-ja.md) adds Japanese
locale acceptance, one unit-word table for all three styles, the auto-word
table and the Japanese number pattern. Japanese shares the general shortest
decimal expansion French uses, so large magnitudes print ICU's rounded
decimal rather than a binary tail. `ja` and `ja-JP` stay distinct in
`resolvedOptions`.

## Evidence

Run `node tests/computed/1730-relativetimeformat-ja.js` (1,642 lines), or
`WATCH_STATE="$PWD/build/1730-watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1730-relativetimeformat-ja`
with a baseline at `$WATCH_STATE/pm/litebird`: Chromium 158 agrees with Node;
1,633 baseline differences are mended, with zero LOST. The native suite pins
exact Japanese strings and parts, including `1 分以内`, `一昨日`, narrow
`0日前`, `1,234.5 秒前` and the 18-digit grouping edge.

## The revert, and the re-land

This work first merged on 30 December 2026 at 04:33 UTC as pull request #1682
(head `85af719`, commit `81db5346a`). It left `main` the same day with the
other sixteen pull requests of that lot: `3cd387b45` ("Revert Merge pull
request #1691 ... restores the tree of 74a938c") undid the merge that had
carried an unlanded tree into `main`, and a revert that restores an older tree
takes everything that landed after it. Nothing failed: the four older
RelativeTimeFormat suites went back to asserting that `ja` is refused and
passed, the table in `docs/tasks/1311-the-rest-of-intl.md` said `ja` was open
again, and no scoreboard moved. Finding
[1722](../findings/1722-the-revert-took-the-pages-with-it.md) says what that
kind of revert takes and why nothing noticed. This pull request re-adds the
same change under its own number, as [phase 1722](../phases/1722-the-canvas-corpus-restored-and-extended.md)
did for its reverted pages: the engine hunk, the four older suites' `zh`
assertion, the oracle, the suite, the finding and the phase file, all renamed
from 1682 to 1730.

## Still open

`Intl.RelativeTimeFormat.supportedLocalesOf`, other locales, and the rest of
`Intl` listed in the task file.
