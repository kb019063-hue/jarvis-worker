# Finding 859 — which node a range's boundary may be in

Status: **open**. The lane is Phase 859's
(`docs/phases/859-a-range-named-by-two-boundary-points.md`): 200 generated pages,
5,402 graded answers, **0 excluded** — the two references agree on every graded
answer — and **763 answers this engine gives that both of them refuse**. One cause,
asked of six operations, and 4,639 answers that agree to the character.

That the lane finds one cause and not six is itself the measurement: a `Range` is
the first object model in this family where this engine agrees with two independent
implementations on essentially everything. The 29-question probe, the corpus's 41
question shapes, the four trees, the mutating operations and the four errors all
agree; the one thing that does not is a question about **which nodes may be a
boundary**.

## The cause

**An `Attr` may be a range's boundary container, and this engine refuses it** — 763
answers, one refusal read six ways.

DOM §5.2.2, *set the start or end*: "If node is a doctype, then throw
`InvalidNodeTypeError`" — a doctype and nothing else. An `Attr` passes that check,
and the offset is then validated against `node`'s own children, of which an `Attr`
has none — so offset 0 is a point in it and offset 1 is an `IndexSizeError`. Both
references do exactly this:

| operation | jsdom 31 and Chromium 158 | this engine |
| :--- | :--- | :--- |
| `r.setStart(el.attributes.getNamedItem('id'), 0)` | sets the point | `TypeError` |
| `r.setEnd(el.attributes.getNamedItem('id'), 0)` | sets the point | `TypeError` |
| `r.setEnd(el.attributes.getNamedItem('id'), 1)` | `IndexSizeError` | `TypeError` |
| `r.startContainer` afterwards | the `Attr`: `nodeName 'id'`, `nodeType 2`, offset 0 | unreachable |
| `r.toString()` from that point to a text node | `''`, and the range reads collapsed at the text point | unreachable |
| `r.commonAncestorContainer` | `P#b`, `DIV#b` — the tree the other end is in | unreachable |

The engine's refusal is a `TypeError`, so it is not even the error the
specification would name if it were right to refuse: a page that catches
`InvalidNodeTypeError` from `setStart` — the documented way to tell "not a valid
boundary" from "not a node at all" — sees a different exception here.

It is the third cause in three lanes of the engine being *stricter* than both
references rather than laxer: Phase 853 recorded `insertRule` refusing a rule both
references take (a block closed at EOF, an empty media query list), and this is the
same shape one object model over. The lanes' earlier finds were all the engine
accepting what should be refused; the recent ones are the mirror.

## What agrees

Everything else, and the list is worth having because it is what a `Range` is: the
text a range covers across element boundaries; `collapsed`; `startContainer`/
`startOffset`/`endContainer`/`endOffset` after every setter including
`setStartAfter`/`setStartBefore`/`setEndBefore`/`setEndAfter`; the collapsing of a
backwards range; `commonAncestorContainer`; the fragment `cloneContents` builds
(child count, text, first and last child); `selectNode` and `selectNodeContents`;
`collapse(true/false)`; the four `compareBoundaryPoints` modes; `comparePoint` and
`isPointInRange` at the three interesting offsets; `intersectsNode`; `cloneRange`
independence; `detach`; the static constants and their values (0, 1, 3, 2);
`createContextualFragment` in an element and in a `<td>` context (`<tr>` parsed in a
cell); `surroundContents` inside one text node and refused across element
boundaries with `InvalidStateError`; `insertNode` splitting a text node and moving
both ends; the shape of a partial `extractContents`; `deleteContents`; and the four
errors a range throws — `IndexSizeError` for an offset past the end,
`InvalidNodeTypeError` for a doctype, `NotSupportedError` for a bad comparison
mode, `InvalidStateError` for a partial surround.

## The ledger's 763 lines

One line per `(case, subject, question)`: 600 of them are the three setters, which
every case asks, and 163 are the reads that a case draws at random and that the
refused boundary makes unreachable. A fix takes all 763 at once, which is what a
one-cause lane's ledger is for: the block of lines disappearing *is* the fix
landing.
