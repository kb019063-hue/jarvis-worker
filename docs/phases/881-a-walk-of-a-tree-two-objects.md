# Phase 881 — a walk of a tree, two objects, by three implementations

`TreeWalker` and `NodeIterator` are DOM's two ways to walk a subtree: a
`whatToShow` bitmask, a filter that accepts, skips or rejects a node, and a cursor
— `currentNode` for one, `referenceNode` with `pointerBeforeReferenceNode` for the
other. The six earlier differentials here ask style objects (806, 814, 847, 853)
and `Range` (859); this asks the walkers, which are the object model where a
filter's three answers have to mean three different things: `FILTER_REJECT` prunes
a subtree in a `TreeWalker` and does not in a `NodeIterator`, where it is
`FILTER_SKIP`.

One case is a page with a small tree, two hosts a mutating walk may rewrite, and a
programme of walker questions. Each question builds its own walker or iterator and
is wrapped, so a throw is an answer; the corpus is `tools/computed/walkers.py`, the
runner `tools/computed/diff_walkers.py`, and the grading `tools/computed/grading.py`.

[Finding 881](../findings/881-a-walk-of-a-tree.md) records the result: **4,387 answers
graded, 0 excluded, 0 disagreements** — the first lane in this family with nothing
to fix — and an oracle that had a hole in it, which is the other half of the phase.

## The probe

23 questions on one tree, both objects, every navigation method, a filter that
skips, one that rejects, one that counts its calls and one that throws, the
constants and the two `toStringTag`s: jsdom 31.0.0 and Chromium 158.0.0 agreed on
**all 23**, down to `FILTER_REJECT` giving `Pa` where `FILTER_SKIP` gives `Pa,Bc`,
the `NodeIterator`'s reference pair before and after `nextNode()` (`DIV true | DIV
false`), the filter's call count (3), and the `RangeError` a throwing filter
propagates. Twenty more questions of the awkward kind — a filter returning `1.5`,
`'1'`, `true` or nothing; `whatToShow` of `-1` and of `4294967296 + 1`; a walker
whose root is removed mid-walk; a filter that removes the node it is judging; a
`Document` root; `currentNode` set to a `DocumentFragment` — agreed too, and so did
this engine, on every one.

## The run

```
make diff-walkers
200 cases, 4387 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

`make diff-walkers-mutation` perturbs one text node's content on the page the
engine alone reads: 200 cases perturbed, the answer moved in 82, and the control
passes with the 118 silent ones counted rather than failed on.

The ledger is empty, on purpose, and it is the point: the lane exists so that the
next change to `src/js/DomTraversalBindings.cpp` has a floor to fall through. It is
the only lane in the family where a green run is the finding.

Note the job's name change: CI's `computed-style-differential` job is now
*CSS and DOM object models, against two implementations*, and it runs all seven
lanes' controls, lanes and controls in order — several tools now span both the
CSSOM and the DOM corpora, so naming it after CSS would be a lie.

## The hole the lane found in an oracle

The corpus's first version had a helper with a typo — `texts(list)` pushed
`n.nodeType` where it meant `list[i].nodeType` — so three questions
(`tw-next-text`, `tw-next-comment`, `ni-text`) answered `!ReferenceError` in **all
three** implementations. That is an agreement: the ledger stayed empty, the run
said "every graded answer agrees", and the lane congratulated the engine on
questions it never asked.

What caught it was the **mutation control**: a perturbation that changes a text
node has to move a text question's answer, and no perturbation moved anything, so
the control reported "no perturbation moved an answer, so nothing was learned". The
corpus was fixed, and the hazard is now a check of its own:
`grading.vacuous()` — an answer that is the same exception in all three
implementations measures nothing, unless the question is *about* that exception
(an error question, or one whose name says `throw`).

Run against the other lanes it found more of the same, in Phase 859's range corpus:
`range:read:intersects` and its neighbours asked for offsets past the end of
`el('a').firstChild`, which is a text node in three of the four trees and an
`<i>` element in the fourth — so on that shape all three implementations threw
`IndexSizeError` and the answers were compared as equal. The repair is a helper
(`t('a')`, the first text node inside `#a`) and the guard is now called by the four
lanes that share this grading: a question that throws everywhere fails the run.

The ranges ledger is unchanged at 763 lines after the repair, which says the two
dead questions were never part of the disagreement — they were part of the
agreement, which is worse, because nobody counts it.

## What it is not

- No `TreeWalker`/`NodeIterator` over shadow roots or across documents.
- No `MutationObserver` timing, which is what a walk during mutation would need to
  be measured properly.
- No `Selection`, still unwritten.

## Where it runs

`make diff-walkers`, `make diff-walkers-write`, `make diff-walkers-mutation`,
`make walkers-selftest`.
