# Phase 859 — a `Range`, named by two boundary points, by three implementations

The four earlier differentials in this family ask CSSOM: what a declaration
computes to (806), what the `CSSStyleDeclaration` a script writes does (814), what
a `style` attribute's text parses to (847), and what a stylesheet's rule list is
(853). This phase asks a **DOM** object instead — `Range`, two boundary points on
a tree — because it is the object model with the most specification behind it that
no oracle here had touched: the boundary points and their normalisation, the text
a range covers, the fragments `cloneContents`/`extractContents`/`deleteContents`
build, `insertNode` splitting a text node and moving both ends with it,
`surroundContents` and its partial-containment refusal, the four
`compareBoundaryPoints` modes, `comparePoint`, `isPointInRange`,
`intersectsNode`, `createContextualFragment` in a cell context, `cloneRange`, and
the four errors a range throws.

One case is a page with a small tree and four hosts and a programme of ten to
fourteen range questions; **each question builds a `Range` of its own**, so the
order never carries meaning, and each is wrapped so that a throw is an answer
(`!IndexSizeError`) rather than a dead case. The corpus is
`tools/computed/ranges.py`, the runner `tools/computed/diff_ranges.py`, and the
grading `tools/computed/grading.py`, now with five callers.

[Finding 859](../findings/859-which-node-a-range-s-boundary-may-be-in.md) records
the result, and the result is a different shape from the four CSSOM lanes: on
4,639 of 5,402 answers the three implementations agree exactly — the largest
agreement this family has measured — and every one of the 763 that disagree is the
same question asked four ways.

## The probe

A first probe of 29 questions on one small tree found the two references agreeing
on 10 and then dying: one question that throws took the rest of the script with
it. That is the reason the corpus is built the way it is — `safe(function () {
… })` per question, so the answers after a refusal survive — and after that change
the references disagreed on **nothing** in 5,402 answers. jsdom 31.0.0 implements
the boundary-point rules completely and Chromium 158.0.0 agrees with it down to
the fragment a partial extraction builds and the offsets `insertNode` leaves
behind.

## The first run

```
make diff-ranges
200 cases, 5402 graded answers, 0 excluded, 763 disagreements, 0 unanswered, 0 refusals
ledger    763 line(s); 763 disagreement(s) this run
ok: every graded answer agrees, and the ledger is exact
```

Nineteen seconds. **763 of 5,402 is 14.1%**, and every line is one cause:

| question | answers | refs | engine |
| :--- | ---: | :--- | :--- |
| `setStart(attrNode, 0)` | 200 | no error | `!TypeError` |
| `setEnd(attrNode, 0)` | 200 | no error | `!TypeError` |
| `setEnd(attrNode, 1)` | 200 | `!IndexSizeError` | `!TypeError` |
| the range that boundary names | 56 | `id@0-id@0 true 2` | `!TypeError` |
| a range from that boundary to a text node | 47 | `''`, collapsed to the text point | `!TypeError` |
| its common ancestor | 60 | `P#b`, `DIV#b` | `!TypeError` |

An `Attr` is a node, and DOM §5.2.2's `setStart`/`setEnd` refuse only a
**doctype**: any other node may be a boundary's container, and the offset is
checked against the node's own children — of which an `Attr` has none, so offset 0
is a point and offset 1 is an `IndexSizeError`. Both references do exactly that,
reading the boundary back as `startContainer.nodeName === 'class'`, `nodeType 2`,
`offset 0`, `collapsed true`. This engine refuses the node outright with a
`TypeError`, which is the third lane in a row to find the engine *stricter* than
both references (Phase 853's `insertRule` rows were the first two).

It is one row, not six: a `TypeError` from the same refusal, asked of six
operations.

## What the lane does not find

Everything else. 4,639 answers of pure Range behaviour — the text a range covers,
the fragment `cloneContents` builds, the shape of a partial `extractContents`, the
offsets `insertNode` leaves, `surroundContents` inside one text node and refused
across element boundaries, the four comparisons, the point questions, the four
errors, `cloneRange`, `detach`, the static constants, and a context-sensitive
parse inside a `<td>` — agree with both references to the character. That is worth
recording in a repository whose lanes exist to find differences: the differential
is able to say the engine is right, and here it says so 4,639 times.

## The controls

Five judgements in `--self-test` about this lane's corpus — every question has a
line and every printed line is a question, both canaries are on every page, every
page can be perturbed and the text to change is on it once, every page carries its
hosts and its tree once, and a page whose three answers agree is clean — and
`--mutation` changes one text node's content on the page the engine alone reads:

```
make diff-ranges-mutation
mutation  200 case(s) perturbed; the engine's answer moved in 171, and 29 case(s) moved nothing
ok: every answer the move touched was reported, and nothing else was
```

Twenty-nine cases move nothing because the questions they drew take their boundary
points from element offsets rather than from the text node that changed; the
control counts those rather than failing on them.

## What it is not

- No `Selection` (`getSelection`, `addRange`, `anchorNode`): still unwritten, and a
  selection is a list of ranges with its own rules.
- No `StaticRange`.
- No ranges across documents or shadow roots: the corpus has one document and no
  shadow tree, and a boundary in a shadow root is a question about the tree the
  range belongs to rather than about the range.
- No `TreeWalker`/`NodeIterator`, which Phase 806's family has not asked either.

## Where it runs

`make diff-ranges`, `make diff-ranges-write`, `make diff-ranges-mutation`,
`make ranges-selftest`. CI's job — now *CSS and DOM object models, against two
implementations* — builds once and runs all five lanes' controls, lanes and
controls in that order.
