# Finding 1459: the hint is only honoured while its own frame runs

## The mechanism

Every name access in the tree-walker used to be a walk: compare the name
against each binding of the running environment, then its parent, until the
name answered. The walk is correct and it is linear, and a loop pays it per
access per iteration forever. Phase 1206 made the frame itself free to
rebuild; this phase makes the name free to find.

The observation the hint rests on: by the time a node has resolved a name
once, the *frame* has already done the walk's work — it holds the binding at
a slot, and it knows who shaped it. So the node keeps two words:
which `FunctionNode` shaped the frame the name answered in, and which slot
the answer sits in. The next evaluation of the same node asks
`frame_slot_hint(owner, slot)`: two compares — is the running environment
still a frame of that function, is the slot inside it — and the binding is
in hand. On any miss the walk runs and recaptures; the hint is an
optimisation of the walk, never a replacement for its answer.

Safety is not a property the suite proves of this code; it is a property of
the frame machinery the hint borrows:

- **The owner is the frame's own shaper.** `frame_done` stamps
  `m_frame_owner` once per release (Phase 1206) and `reset_for_reuse`
  clears it, so a pooled frame taken by another function carries that
  function's owner and every of the old function's hints misses against it.
  A hint can only be honoured while a frame of its own function is running —
  which is the only time its nodes evaluate.
- **Planned slots never move.** A sloppy direct `eval` appends its `var`s
  after the planned region and `delete` removes only eval-made bindings
  there, so a captured index keeps its name for as long as its owner
  matches. The shapes that change a planned slot (a lost slot) are refused
  by `frame_done` and rebuilt by the binder.
- **The flags are live.** The hint finds a binding; the TDZ and `const`
  checks that were already there do the refusing. Nothing about a hint
  bypasses a check, and the two checks a hint path *could* have skipped turn
  out to be unreachable through a hint at all (see below), which is why they
  are also correct to keep.
- **Enclosing scopes are structurally out of reach.** The capture guard is
  `cur == env.get()` inside a walk that visits one environment at a time —
  the same loop `lookup` ran — so a name answered in an enclosing scope is
  never written down as if it were this frame's slot. The earlier
  formulation (a range check over the running environment's binding vector)
  was behaviourally identical but rested on pointer arithmetic between
  vectors; the structural guard makes the same claim without it.

## What a suite can and cannot see

Two mutations of the new code are killed by
`tests/suites/1459-a-name-the-frame-already-found-is-found-by-slot.cpp`
(hint answers slot 0; the update fast path drops `is_initialized` and a TDZ
update through a live hint writes `undefined + 1`). Two more were built and
run and *survived*, and the reasons are the interesting part:

- **Dropping the owner compare** cannot change an answer: a node's hint is
  consulted only while its own function's frame is running, so the compare
  is always true when the slot is meaningful and the only frames where it is
  false (a `with` sub-environment, a frame of another function) hold no
  binding the slot could wrongly answer. The compare stays because the
  invariant belongs where the slot is resolved — one place, not seven call
  sites.
- **Dropping the hint path's TDZ check** cannot show a difference: a hint is
  captured only by a node that has just answered an initialized binding, and
  the same node in any later call runs in the same program position — after
  an initializer that runs whenever the node runs, against a binding whose
  `is_initialized` never returns to false, in a frame whose binder (if it
  was recycled) starts the slot at the fresh state so the initializer runs
  first. A name read inside the TDZ window is a *different occurrence* of
  the name, whose hint was never captured, and the walk throws for it — the
  suite's `tdzHint` block pins precisely that path.

A pure perf mutation (never capture) is invisible to any suite by design;
`make bench-js-core` is the instrument that sees it.

## Why not a full slot table

A compiler that numbers every binding once (the bytecode VM's answer, Wave 2
row 7 of `ROADMAP.md`) makes lookup O(1) with no validation at all. The
walker cannot: it shares its AST with `eval`, `with`, dynamic `delete`, and
frames the pool re-shapes, so any numbering it writes down must be validated
against the environment that honours it — which is what the two compares are.
The hint is the walker's honest share of that design, not a poor man's
version of it: it buys the same asymptotics for the common case (a loop in a
simple frame) at the cost of a walk-and-recapture on every shape change, and
it hands the whole question to the VM when that lands.

## Files

`include/litebird/js/JsParser.hpp`, `include/litebird/js/JsInterpreter.hpp`,
`src/js/JsEval.cpp`, `tests/suites/1459-a-name-the-frame-already-found-is-found-by-slot.cpp`
