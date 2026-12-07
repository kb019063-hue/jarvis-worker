# Phase 894 — a selection, its anchor and its focus, by three implementations

Seven differentials asked style objects (806, 814, 847, 853), a `Range` (859) and
the two walkers (881). This asks the browser's own range: `window.getSelection()`,
the object `document.getSelection()` returns, with an **anchor** and a **focus**
that need not be in document order, the ranges it holds, `collapse`,
`setBaseAndExtent`, `extend`, `selectAllChildren`, `addRange`/`removeRange`,
`isCollapsed`, `type`, and what `deleteFromDocument` leaves behind.

It is the object model where a **backwards selection** is the interesting question.
A `Range` knows a start and an end; a selection knows a base and an extent, and
which one is the anchor is part of its state. An implementation that keeps a
selection as a range can still answer `anchorNode` correctly for a forward
selection — and cannot for a backwards one unless it keeps the direction somewhere
else. That is the defect this lane found.

One case is a page of three blocks (`a` with the text `one`, `b` with `two`, and
`c` with text, a nested `<b>` and text again), two hosts a question may empty, and
a programme of selection questions. Each starts from a cleared selection and is
wrapped, so a throw is an answer and no question sees what the one before it left.
The corpus is `tools/computed/selection.py`, the runner
`tools/computed/diff_selection.py`, the grading `tools/computed/grading.py` — which
still carries Phase 881's vacuity check, called here too.

[Finding 894](../findings/894-what-a-selection-keeps.md) records the run.

## The probe

23 questions, then 17 more with a fresh page each: jsdom 31.0.0 and Chromium
158.0.0 agreed on 18 of 23 and 13 of 17, and **every** disagreement was one of
three shapes the lane now excludes rather than grades:

| question | jsdom 31 | Chromium 158 | excluded because |
| :--- | :--- | :--- | :--- |
| `toString()` across a block boundary | `"onetwo"` | `"one\n\ntwo"` | the two make different text of the same selection |
| `direction` | `undefined` (no such property) | `forward` / `backward` / `none` | jsdom has no `direction` |
| `containsNode(node, true)` | `false` | `true` | they disagree about a node a selection only partly covers |

Everything else agrees, down to the empty state (`0 true None "" null`), the anchor
and focus a backwards `setBaseAndExtent` leaves (`b@2 a@1`), `collapseToStart`/
`collapseToEnd`, `type`'s progression `None → Caret → Range`, the `IndexSizeError`
for an offset past the end and for a second range, and `[object Selection]`.

## The run

```
make diff-selection
200 cases, 4239 graded answers, 0 excluded, 632 disagreements, 0 unanswered, 0 refusals
ledger    632 line(s); 632 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

**632 of 4,239 is 14.9%**, in two causes:

| cause | answers | refs | engine |
| :--- | ---: | :--- | :--- |
| `Selection.extend()` is not there | 461 | `function`, and `extend` moves the focus | `undefined`; `extend(...)` throws `TypeError` |
| a backwards selection loses its anchor | 171 | `anchor b@2, focus a@1` | `anchor a@1, focus b@2` |

The first is one missing method read four ways: `typeof s.extend` is `undefined`
(and reads `undefined` in a list of the interface's methods), `s.extend(text, 2)`
throws `TypeError` instead of moving the focus, and `extend` with an offset past
the end throws `TypeError` where both references throw `IndexSizeError` — the
distinction a page uses to tell "no such method" from "bad argument", gone.

The second is the interesting one. `setBaseAndExtent(btwo@2, aone@1)` — a backwards
selection — reads `anchor b@2, focus a@1` in both references and `anchor a@1, focus
b@2` here: the engine stores the selection as a range and derives the anchor from
document order, so a selection dragged backwards reports its ends the wrong way
round. The range underneath is right (start `a@1`, end `b@2` in all three), which
is why `toString()`, the range questions and `deleteFromDocument` all agree — the
defect is exactly the one thing a range cannot hold.

Two rows, nothing fixed here.

## The controls

Five judgements in `--self-test` about the corpus, `--mutation` changing one text
node's content on the page the engine alone reads:

```
make diff-selection-mutation
mutation  200 case(s) perturbed; the engine's answer moved in 102, and 98 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

and Phase 881's `grading.vacuous()` — no question here is the same exception in all
three implementations — runs in the lane as well, so a question that is dead on
arrival fails the run rather than agreeing with itself.

## What it is not

- No `direction` and no `containsNode(node, true)`: the references disagree, and the
  lane says so rather than pick a side.
- No `modify()` (Chromium's keyboard-driven extension, which jsdom does not have).
- No selection across shadow roots or iframes, and no `user-select` behaviour: the
  lane asks the object, not what a pointer does to it.
- No `toString()` across a block boundary, which is the exclusion above.

## Where it runs

`make diff-selection`, `make diff-selection-write`, `make diff-selection-mutation`,
`make selection-selftest`. CI's job — *CSS and DOM object models, against two
implementations* — runs all eight lanes' controls, lanes and controls in order.
