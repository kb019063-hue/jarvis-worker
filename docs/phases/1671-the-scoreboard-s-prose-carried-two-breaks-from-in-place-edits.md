# Phase 1671: the scoreboard's prose carried two breaks from in-place edits

Two sentences of the web-platform-tests lane had been edited in place until they
no longer said anything. Both are records a later agent reads as evidence —
`tests/wpt/README.md` explains why a failure is listed, `docs/metrics.json` is the
ledger `make check-numbers` reads — so a broken one is worse than a missing one.

Neither is a typo someone typed. Both are the residue of a rewrite that replaced a
span of text without noticing the span's edges, which is what a scripted edit of a
long single-line paragraph does.

## 1. A word joined to its neighbour

`tests/wpt/README.md`, the roll-up paragraph: `Phase 1539 took 36 ofits rows out as
a rule`. `git blame` gives `64b1db9892` (Scoter, #1598, 29 December 05:19), and that
commit's own diff shows how: the line it removed ended at the wrap,

```
- …(Phase 1457 vendored it, Phase 1539 took 36 of
```

and the line it added kept the next word on the same line — `…took 36 ofits rows
out as a rule`. The newline that fell between `of` and `its` was deleted along with
the old line's end. Repaired to `36 of its rows`.

## 2. A clause cut short

`docs/metrics.json`, the `wpt` note: `…19,612 to 19,685; its \`make asan-wpt\` floor
and its \`--max-absent-listing\`  Phase 1539 took 36 of url/'s rows…`. Two spaces,
then a new sentence: the clause names two bounds and predicates nothing of them.
`git log -S` puts it in `bcf97576b` (Phase 1525, *"the floors, the ledger and the
write-ups against main as it is now"*), and the phrase is **not** in that commit's
parent — so Phase 1525 did not truncate an existing sentence, it *wrote* this one
already cut. There is therefore no author's text to restore, and none was invented:
the clause was removed, and the note now says where the bounds are actually recorded
(the Makefile comment beside them) and that those figures need re-measuring.

## The class, and its extent

Both signatures were searched across every file of `docs/`, the four suite READMEs,
`README.md`, `ROADMAP.md` and `ARCHITECTURE.md`: two spaces followed by a capital
outside a code fence and outside a table or figure, and a lowercase word glued to a
function word. **Five candidates came back and every one is legitimate** — preserved
whitespace inside a backticked example: `` `  screen  ` ``, `` `Speex   ` ``,
`` `a  ` ``, `` `5px 5.000px` ``, `` `  SCREEN ,  print` ``. So the class is exactly
these two breaks, both in the WPT lane's records.

What is *not* in the class is worth saying: the figures themselves were right.
`make check-numbers` passes over both files as they stand, and 19,863 / 20,837 in
513 files with 974 listed is what `make wpt` printed on the merged tree at
`cdbcf5170` (Phase 1616). Nothing here is a number being quietly adjusted.

## What this pull request does not touch

No engine file, no test, no manifest, no listing row, no floor. The one real
discovery — that the sanitizer lane's second measurement is anchored to a corpus
that no longer exists — is filed rather than changed, because `make asan-wpt` is
CI's and must not be run in a sandbox (AGENTS.md, "What done means"; two sandboxes
have been lost with the work in them). It is [task
1671](../tasks/1671-the-sanitizer-lane-s-floor-quotes-a-corpus-that-no-longer-exists.md).
