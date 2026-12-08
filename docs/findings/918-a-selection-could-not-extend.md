# Finding 918 — a selection could not extend

**Severity:** a page's documented fallback was unreachable: `Selection.extend`
is the method shift-click and a keyboard extension use (DOM §5.6.6), and this
engine had no `extend` at all — `typeof window.getSelection().extend` was
`undefined`, the one `undefined` in a list of the interface's thirteen
methods. Phase 894's selection differential (200 pages, 4,239 graded answers)
put **461 answers** on it: `typeof-extend` and the `methods` list across every
case, `s.extend(text, 2)` throwing `TypeError` where both references move the
focus and leave the anchor, and `s.extend(text, 99)` throwing `TypeError`
where both references throw `IndexSizeError`. That last pair is why the row
was its own line: a page that catches `IndexSizeError` and clamps the offset
cannot tell "your offset was wrong" from "there is no such method", so the
documented fallback path could not run here.

**Found by:** the task row itself, from Phase 894's differential
(`docs/findings/894-what-a-selection-keeps.md`, cause 1), which named the
461 answers and the two consequences. This phase re-measured the same lane
before and after: the ledger went 632 → 0, Phase 911 taking the 171
backwards answers and this one the 461, leaving
`tests/computed/selection-ledger.txt` header-only — every graded answer of
the lane agrees.

**What changed:** `Selection.extend(node, offset)` exists
(`src/js/DomTraversalBindings.cpp`, beside `setBaseAndExtent`, which it
mirrors): the Node argument converts first (not a Node, `null` or a missing
offset is `TypeError`), an empty selection throws **`InvalidStateError`**, an
offset past the node's length throws **`IndexSizeError`** as `collapse`'s
does, and a valid call keeps the anchor — whichever end
`SelectionState::anchor` names — moves the focus to `(node, offset)`, and
stores the range in document order with `backwards` set when the focus
landed before it, exactly as `setBaseAndExtent` does (Phase 911's direction
model, which landed on `main` while this work was in flight).

The empty-selection answer is the one the row guessed wrong: the row said
`TypeError`, but the Selection API's own `extend()` steps say "If this is
empty, throw an `InvalidStateError`", jsdom's `Selection-impl.js` throws
`InvalidStateError` ("There is no selection to extend."), and Chromium's
`DomSelection::extend` throws `InvalidStateError` ("This Selection object
doesn't have any Ranges.") — all three read on 8 December 2026. The engine
now follows them; the suite pins it.

**What this does not fix:**

- ~~Which end reads as `anchorNode`/`focusNode` after a **backwards**
  extend~~ — that was the direction model, row 21's task, and Phase 911
  landed it on `main` while this pull request was in flight; `extend` keeps
  its anchor through `SelectionState::anchor` and sets `backwards` when the
  focus lands before it, so the two ends read as given. The suite asserts
  it.
- The step-1 root check (a `node` whose tree root is not the selection's
  document aborts with no effect): this engine's `extend`, like its
  `setBaseAndExtent` and `collapse`, does not make it. The lane's corpus
  asks no detached-tree question, so the three implementations are not
  measured there; the inventory belongs with its siblings, not to this
  method alone.
- The lane's corpus does not ask `extend` on an empty selection (every
  corpus question collapses first); that answer is pinned by
  `tests/suites/918-a-selection-extends-without-moving-its-anchor.cpp`
  against the specification and both references' sources, not graded by the
  differential.
