# Finding 881 — what a walk of a tree agrees on

Status: **closed — nothing to fix**, and that is the finding. The lane is Phase
881's (`docs/phases/881-a-walk-of-a-tree-two-objects.md`): 200 pages,
**4,387 answers graded, 0 excluded, 0 disagreements, 0 unanswered, 0 refusals**.

jsdom 31.0.0 and Chromium 158.0.0 agree on every graded answer, and this engine
agrees with both of them on every one. The first six lanes found 193, 69, 498, 763,
1,119 and 763 answers to repair; this one finds nothing, and in a repository whose
lanes exist to find differences that is worth a file of its own — it is the
evidence that the engine's `TreeWalker` and `NodeIterator` are the same objects the
two references implement, and the floor a future change to them has to keep.

## What agrees

- **The three answers a filter has**, in both objects: `FILTER_ACCEPT`,
  `FILTER_SKIP` and `FILTER_REJECT`, including the difference that makes the pair
  worth having — a rejected node prunes the subtree under it in a `TreeWalker`
  (`Pa` for a rejected `a` with children) and does not prune anything in a
  `NodeIterator` (`DIVroot,Pa,Bc`), where it is a skip.
- **A filter's coercions**: returning `1.5`, `'1'`, `true` or nothing is the same
  answer in all three; a function object with an `acceptNode` property is an object
  with an `acceptNode` property; a filter that throws propagates its own exception
  (`RangeError`, and even a thrown number, `typeof x` included).
- **`whatToShow`**: `SHOW_ELEMENT`, `SHOW_TEXT`, `SHOW_COMMENT`, `SHOW_ALL`, `0`,
  `undefined`, `-1` (read back as `4294967295`) and `4294967296 + 1` (read back as
  `1`), with the same nodes walked in each.
- **The cursor**: `currentNode` read and written, set to a node outside the root, to
  a `DocumentFragment`, or to `null` (the same `TypeError` in all three); the root
  rejected by its own filter; the filter never called for a node outside the root.
- **Navigation**: `parentNode`, `firstChild`, `lastChild`, `nextSibling`,
  `previousSibling`, `nextNode`, `previousNode`, each at the edges — the first
  `previousNode()` from the root is `null`, `nextNode()` after the last node is
  `null` and leaves the cursor where it was, `nextSibling`/`firstChild` from a leaf
  are `null` and leave it where it was.
- **`NodeIterator`'s pointer**: `referenceNode` and `pointerBeforeReferenceNode`
  through `nextNode`, `previousNode`, and the alternation that makes an iterator
  different from a walker (`next, next, prev, next`), the root's own filtering, the
  filter's call list, `detach()` twice, and `Object.prototype.toString.call` —
  `[object NodeIterator]` for one, `[object TreeWalker]` for the other.
- **Walking a tree that changes under the walk**: a node removed ahead of the
  cursor, a node removed behind it, a node appended ahead of it, and a filter that
  removes the node it is judging.

That list is long because the two references agree on all of it; a lane that
disagreed more would have been easier to write about and would have told less.

## The hazard the lane found instead

A corpus can agree with itself. Phase 881's first corpus had a helper typo that
made three questions answer `!ReferenceError` in all three implementations: three
agreements, an empty ledger, and a green run over questions that were never asked.
The mutation control found it — nothing moved when the text changed — and the check
is now `grading.vacuous()`, called by the four lanes that share the grading. Applied
to the other corpora it found the same shape in Phase 859's range corpus (offsets
past the end of `el('a').firstChild` on the tree where that node is an element),
which is repaired in the same pull request.

So the lane's second result is a rule: **an answer that is the same exception in
all three implementations is not an agreement, it is a question the corpus got
wrong**, and the run fails on it unless the question is about that exception.

## Rows

None. Nothing here is fixed or opened.
