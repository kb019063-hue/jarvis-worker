# Phase 1459: a name the frame already found is found by slot

## What was wrong

`docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`
left open, first of four: *per-access linear binding lookup* — reading and
writing a local name walked the scope chain and compared the name against
every binding of every scope it crossed, on every access, for the whole life
of a program. Phase 204 had taken the per-iteration double walk out of `i++`
and Phase 1206 had kept the frames' names so a call rebuilds nothing, but the
*lookup* itself never got cheaper: a loop body that reads `i` and `s` paid
two linear walks per iteration, every iteration, and `call` stayed at
~420–460 ns/call (~14–15× Node on the focused batches).

## What changed

The tree-walker now writes down, once, where a name lives, and asks by slot
after that.

`include/litebird/js/JsParser.hpp`: `IdentifierExpr` carries a mutable
`SlotHint{ const void* owner; uint32_t slot; bool valid }` — no name, no
count, nothing to revalidate beyond two compares.

`include/litebird/js/JsInterpreter.hpp`: a call frame already remembered the
`FunctionNode` that shaped it (`m_frame_owner`, Phase 1206); that pointer is
now the hint's *owner*. `frame_slot_hint(owner, slot)` answers the binding
only when the running environment's owner is that exact node and the slot is
inside its bindings — the whole validation is two compares; `own_index`
turns a found binding back into a slot; `find_own`, `lookup` and `bindings()`
are public so the evaluator can walk and capture without going through
`try_*` friends. `Reference` carries `has_slot`/`slot_owner`/`slot` so a
resolved name keeps its slot from resolve to read or write.

`src/js/JsEval.cpp`: every path that answers an identifier —
`try_lookup_identifier`, `resolve_identifier_reference` (so `read_reference`
and `write_reference` skip the second `find_own` the reference used to pay),
`lookup_identifier`/`lookup_identifier_into` (the callee of a call),
the `=` target, `resolve_reference`'s identifier arm, and `eval_update`'s
fast path — checks the node's hint first and falls back to the chain walk on
any miss, recapturing as it goes. Capture happens where the walk already
stands: `try_lookup_identifier` (both its `with`-ancestor arm and its plain
arm), `resolve_identifier_reference`, and `eval_update`. The plain arms walk
one environment at a time — the same loop `lookup` ran — so the capture's
guard is structural: a binding is captured only when `cur == env.get()`, and
a hit in an enclosing scope is out of the hint's reach without any pointer
arithmetic. Only a simple synchronous frame is hint-eligible
(`frame_done` stamps `m_frame_owner`; `reset_for_reuse` clears it, so a hint
against a recycled frame misses and the walk recaptures).

The staleness invariants are the ones the frame pool already keeps:

- a hint is consulted only while a frame its own function shaped is running,
  so a pooled frame taken by another function answers nothing;
- a sloppy direct `eval` only *appends* bindings after the planned region
  and `delete` only removes eval-made bindings there, so a captured slot
  keeps its name while its owner matches;
- TDZ and `const` are read from the binding's live flags on the hint path
  exactly as on the walk path — the hint finds the binding, the checks it
  already had do the refusing;
- a node evaluated under a `with` sub-environment walks, because a `with`
  scope owns no frame bindings and its owner is null.

## Measurement

Against the pre-change binary
(`python3 tools/bench/bench_js_core.py build/litebird --baseline
build/litebird-main --no-reference`; Node `v22.22.3`; the host moves numbers
±20% run to run, so every figure is a range over the day's batches):

- full 15-rep pass: `loop` **1.13×** (300.5 → 340.2 ms), `property` **1.09×**
  (830.5 → 901.7 ms), `call` **1.05×** (550.7 → 576.1 ms), `recursion`
  **1.07×** (52.7 → 56.4 ms), `array` **1.15×** (152.0 → 174.5 ms),
  `global` **1.01×** (494.6 → 500.3 ms), `method` 0.98×, `regexp` 0.99×,
  `regexp-var` 0.99×; `total` 3196.7 → 3349.5 ms (**1.05×**).
- focused 31-rep batches, same code: `loop` 1.12×, `property` 1.10×,
  `call` 1.07×, `array` 1.12×.
- after the capture guard was made structural (the last code change), three
  31-rep batches read `loop` 1.11×/1.11×, `property` 1.05–1.07×, `call`
  1.03×/1.03×/1.03×, `array` 1.09–1.10×, `global` 1.00–1.01×,
  `recursion` 1.00–1.03×, `method` 0.96–0.97×, `regexp` 1.00×,
  `regexp-var` 0.98×. The morning's `recursion` 1.07× did not survive the
  hour: the pre-change binary itself measured 1.00× in an A/B rebuilt from
  the pushed commit, so the difference was host drift, not the rewrite.

Honest shape of it: the win is `loop` ~1.11–1.13×, `property` ~1.05–1.10×,
`call` ~1.03–1.07×, `array` ~1.09–1.15×, and `total` ~1.05×, with
`method`/`regexp` a hair under 1.0× — those cases' names are globals and
parameters the hint cannot reach or already answered cheaply, and they pay
the two compares of a dead hint check. Whole test262 (`built-ins language
annexB`, 47,967 tests) stayed identical — 41,442 pass on both binaries, 0
diff either way, run twice (once per code state). `make test` 1254/1254
suites including the new one, cross-origin 114/114.

## Verification

`make -j2 suite SUITE=tests/suites/1459-a-name-the-frame-already-found-is-found-by-slot.cpp`
— one suite, ten numbered blocks: the hint pays on the second call (reads,
updates, compound writes, a callee, every argument shape); the pooled frame
taken by another function between calls (50 interleaved pairs, both still
answer their own names); a sloppy `eval` appending bindings and a `delete`
taking one away (three calls, planned slots never move); closures that
outlive their call against 40 pooled counters and 300 pool churns; TDZ and
`const` live from the binding, including a TDZ window read through a hint
captured on an earlier call and a TDZ update through one; `with` shadowing
an outer name while the frame keeps its own; a chain hit in an enclosing
scope never captured (wide inner frames reading an outer `var`); mapped
`arguments` both ways; recursion and method calls across hundreds of frames;
and a strict sub-`eval` (declared writes answer, undeclared throws, TDZ
live).

The suite kills two mutations and survives two that are unobservable by
construction, each run against the real code:

- **killed — `frame_slot_hint` answers slot 0**: values cross between
  neighbours' slots; the suite's failure join is non-empty.
- **killed — the update fast path drops `is_initialized`**: a `ctr++` in the
  TDZ window through a hint captured on the previous call's walk hit writes
  `undefined + 1` silently; the failure join is non-empty.
- **survived — the owner compare dropped from `frame_slot_hint`**: a node's
  hint is consulted only while a frame that node's own function shaped is
  running, so the compare cannot change an answer; it is kept because it
  states the invariant where the slot is resolved, not because a suite can
  see it.
- **survived — the hint path's TDZ check dropped in
  `try_lookup_identifier`**: a hint is captured only by a node that has just
  answered an *initialized* binding; a frame binding's initializer precedes
  every node that can capture, and runs whenever they run; `is_initialized`
  never goes back to false within a call; a reused frame's binder starts
  each slot at the fresh state so the initializer runs again before any
  post-initializer node can. The read that *can* see a TDZ window is a
  different occurrence of the name whose hint was never captured, and the
  walk throws for it — the `tdzHint` block pins exactly that.
- not killable by a suite at all: the pure perf mutation (hints never
  captured) — semantically silent, the bench is its instrument.

## Still open

The task row keeps what this phase did not take: `EnvScope` still updates
the active scope stack per call; `JsValue::set_property`'s exotic-branch
cost stands as worded; the pool keeps holding frames whose names only save
their re-construction, not their lookup. The bytecode VM (Wave 2, row 7 of
`ROADMAP.md`) supersedes the walker's answer wholesale and stays open.
