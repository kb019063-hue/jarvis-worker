# Phase 913 — the objects a tree hands out, by three implementations

Every differential here so far asked about an **element or an interface**: what a
declaration computes to (806), what a `CSSStyleDeclaration` a script writes does
(814), what a `style` attribute parses to (847), what a stylesheet's rule list is
(853), a `Range` (859), the two walkers (881) and a `Selection` (894). This asks
the objects a DOM hands out in place of an element: `classList` and `relList` —
`DOMTokenList`s that rewrite an attribute as tokens arrive — `attributes`, a
`NamedNodeMap` whose items are `Attr` nodes, `dataset`, a `DOMStringMap` that
mirrors `data-*` in both directions, and the collections a query returns, live
(`children`, `childNodes`, `getElementsByClassName`) or static
(`querySelectorAll`).

One case is a page of ten identical hosts (`class="a b"`, `data-x="1"`), a small
tree of paragraphs, a `<link rel>` and two canaries, and a programme of ten to
fourteen questions drawn from 41. **Every question owns a host of its own**, so no
question sees what the one before it did to a token list; every question is
wrapped, so a throw is an answer; and `grading.vacuous()` runs here too, so a
question that is the same exception in all three implementations fails the run.

[Finding 913](../findings/913-what-the-objects-a-tree-hands-out-agree-on.md)
records the result: **4,412 answers graded, 0 excluded, 0 disagreements** — the
second lane in a row with nothing to fix, and the ledger is empty on purpose.

## The probe

25 questions, then 21 harder ones: jsdom 31.0.0 and Chromium 158.0.0 agreed on 25
of 27 and on 20 of 21. What agreed is the whole of the interface worth asking:

| question | both references |
| :--- | :--- |
| `classList.add('a')` twice | `a b`, `length` 2 — no duplicate |
| `classList.toggle('a', false)` then `('zz', true)` | `false`, `true`, `b c zz` |
| `classList.replace('a', 'aa')` | `false`, `b c` — false when the token is absent |
| `classList.add('')` / `add('a b')` | `SyntaxError` / `InvalidCharacterError` |
| `classList.value = '  c   d '` | `c d`, `length` 2 — the attribute rewritten |
| `attributes` after `setAttribute('a', '3')` | `id, data-x, a=3, b=2` — order kept, value replaced |
| `dataset.fooBar = '9'` | `data-foo-bar="9"` both ways |
| `children` after an append | `5→6`, and `item()` is the index |
| `querySelectorAll('p')` after an append | `3→3` — static |

The two disagreements are shapes the lane excludes and the corpus does not ask: the
identity of a `getElementsByTagName` result (jsdom makes a new object per call,
Blink returns the same one) and the source text of a native method.

## The run

```
make diff-collections
200 cases, 4412 graded answers, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals
ledger    0 line(s); 0 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

`make diff-collections-mutation` renames one token on one host on the page the
engine alone reads: 200 perturbed, the answer moved in 81, and the control passes
with the 119 silent ones counted — a question about a host the rename does not
touch moves nothing, which is the fact rather than a failure.

## Two clean lanes in a row

Phase 881 found nothing in the walkers and this finds nothing in the collections.
That is worth saying plainly, because it changes what a lane should look for next:
the engine's **DOM object models** — walkers, selections, ranges, token lists,
attribute maps, live and static collections — are the same objects two independent
implementations expose, answer for answer. What the earlier lanes found was in
three other places: the **cascade and the serialiser** (806, 814, 847, 853, 894),
the **strictness** of a refusal (853's two `insertRule` rows, 859's `Attr`
boundary), and a **missing method** (894's `extend`). The next lanes should aim
there — and at what the two references *disagree* about, which is where a third
opinion is needed and no oracle exists yet.

The lane is worth keeping anyway: it is a floor. A change to `classList` or to a
collection's liveness that breaks a spec answer fails the run here, and
`make diff-collections` costs nineteen seconds.

## What it is not

- No `NamedNodeMap` mutation errors the references word differently
  (`InUseAttributeError`) and none of `toggleAttribute`, which is an element method
  rather than a collection's.
- No `HTMLCollection` iteration protocol or `namedItem` beyond the one case the
  corpus asks.
- No `CSSStyleDeclaration` as a collection (`style.item`, `style.length`), which
  Phases 814 and 853 already ask from their side.
- No `FormData`, `FileList` or `DOMRectList`: each is a collection of something the
  lanes here do not otherwise ask.

## Where it runs

`make diff-collections`, `make diff-collections-write`,
`make diff-collections-mutation`, `make collections-selftest`. CI's job — *CSS and
DOM object models, against two implementations* — runs all nine lanes' controls,
lanes and controls in order: 200 pages each, about three minutes for the nine.
