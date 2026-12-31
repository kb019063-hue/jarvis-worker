# Phase 1740: a frame runs across documents

## What was wrong

The task row "Every waiting animation callback runs in one frame" left its
last item: *a frame across documents.* A parent's callbacks and an iframe's
run in an order a browser interleaves by document; Litebird ran them in
registration order on the one loop. A page that asks for a frame in a
parent after the same frame in a child, or that nests frames, saw the
callbacks of the documents it asked for later run first — the order the
callbacks were asked for, not the order the documents stand in.

## What changed

`include/litebird/js/EventLoop.hpp`, `src/js/EventLoop.cpp`,
`src/js/JsInterpreter.cpp`.

- `TimerTask` carries the document a frame callback belongs to
  (`frame_doc`), and `set_animation_frame` takes it as an argument.
  `requestAnimationFrame`'s binding (`src/js/JsInterpreter.cpp`) hands over
  the document it was registered in — the interpreter's own `m_document`,
  which `navigate_document` keeps current when a frame's document loads.
- `begin_animation_frame` orders the frame's callbacks by the place of
  each document in the document tree: `frame_document_path` walks each
  callback's document up `parent_document()` to the root, recording the
  index of each frame element in its parent's `live_frame_elements()`, and
  the callbacks are sorted by that path, lexicographically — the root
  document's path is empty, its first iframe's is `{0}`, that iframe's
  first iframe's is `{0, 0}`. Callbacks of one document keep the order
  they were asked for (a stable sort).
- The frame's batch in the settle run (`run_until_idle`) sorts its due
  timers by zero-delay, due time and sequence; the frame callbacks are now
  ordered among themselves by document path in that same sort, so the
  document order survives the batch's ordering rather than being undone by
  it.

## Measurement

This is a behaviour change, not a cost one: the ordering is a sort of the
frame's callbacks (a handful per frame) over a path walk of at most the
frame's depth in the document tree. No speedup is claimed. The verification
is the suite.

## Verification

`tests/suites/1740-a-frame-runs-across-documents.cpp` — two subtests, each
settling exactly one frame:

1. **A nested tree, asked for out of tree order.** A parent with a frame
   inside a frame: the outer frame's script asks for its callback first,
   the root asks for its next (from a zero timeout that runs before the
   inner frame's document loads), the inner frame's script asks for its
   last. The one frame takes all three and runs them root, outer, inner —
   the document tree's order, not the asking order (which is outer, root,
   inner). Each callback is handed the frame's time on its own document's
   grid (each document has its own time origin, so the stamps are equal
   within a document and on the grid across documents, as Phase 1476's
   rule gives them).
2. **Two sibling frames.** The root asks for its frame after both frames'
   scripts have asked for theirs; the frame runs root, first, second — the
   order the frame elements stand in the tree, not the asking order.

The suite kills the change deterministically: with the document order
removed (the frame's callbacks sorted by asking order alone, which is what
the code did before this phase), both subtests' order assertions fire —
the observed order is the asking order, not the tree's.

- `make -j2 test`: the full suite with the new one; the two timing flakes
  known to this environment (`906-getcomputedstyle-with-many-container-
  rules`, a self-calibrating bench with ±20% drift, and the worker
  startup suite under parallel load) fail on the base commit as well and
  pass in isolation — A/B'd against the base, not regressions.

## Still open

None. The row's last item is closed by this phase; the row is rewritten to
say so.
