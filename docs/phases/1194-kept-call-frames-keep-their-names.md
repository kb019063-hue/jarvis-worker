# Phase 1194: kept call frames keep their names

## What was wrong

Row 110 of `docs/tasks/the-tree-walkers-per-iteration-cost-is-measured-since-phase.md`
left four named costs open after Phase 836. This phase takes two of them:

- **Recycled frames clear and re-construct every `Binding`.** `clear_for_pool`
  dropped the whole binding vector (names and all), so the next call of the
  same function rebuilt every `Binding` — a `std::string` name copy, a
  `JsValue` and the flag bits per parameter, `var`, `this` and internal slot —
  through `define_fresh`, and re-walked `var_names` with `has_own` to do it.
  The vector's capacity stayed reserved (Phase 455), so no allocation moved,
  but the reconstruction itself ran per call.
- **`js_check_stack` recomputed the thread's stack floor per expression**
  (the row's "~2% of the profile, caching it unproven"). `stack_floor()`
  derived the same number from `thread_stack_base()` on every call, and
  `stack_is_exhausted()` reached it through a `noinline`
  `current_stack_pointer()` call — once per `eval_into` entry, and once more
  on every `continue` pass of its loop (Conditional and Sequence re-enter the
  switch without deepening the native frame).

## What changed

`include/litebird/js/JsInterpreter.hpp`: a released call frame keeps its
binding *names* — only the values are dropped (`clear_for_pool` walks the
frame's bindings and resets each `value` to `undefined`, and a scope that was
no call frame still loses everything). The scope remembers the `FunctionNode`
that shaped its bindings and how many slots that shape made
(`m_frame_owner`, `m_frame_slot_count`, recorded by `frame_done`). The next
call of the same function takes the frame back (`frame_reusable`) and writes
its slots in place through a `FrameBinder`: each `put` re-checks the name it
is about to write against the slots written so far, overwriting an owned slot
or renaming the next one, and resets the flag bits a fresh binding would get.
Anything else — another function's frame, a reshaped frame (an `eval` in the
body that added a binding, a `delete` that removed one), a scope with a hash
index, masked places or a catch name — falls back to the ordinary rebuild
(`reset_for_reuse`, which drops the kept names first). `frame_done`
normalises the frame to what its call actually wrote, erasing anything a body
appended and refusing the frame if any slot went missing, so the next call
meets exactly the shape its own binder will write.

The two simple-sync call paths (`invoke_sync_function`,
`prepare_sync_call`/`enter_pending_sync_call_into`) acquire through
`acquire_function_frame` and bind through one `FrameBinder` per call;
`bind_simple_sync_params` and `bind_non_arrow_special_slots` write through it.
The non-simple paths keep `acquire_env` and the plain `define_fresh` builds.
Correctness does not rest on the gate: a reused frame and a freshly built one
are identical after the binder and `frame_done` have run, whatever the gate
decided.

`include/litebird/common/StackLimit.hpp`: the floor is derived once per
thread (`stack_floor_for`) and remembered, keyed on the bounds it came from
(`stack_is_exhausted` reads the cache; the snapshots re-derive if the bounds
ever change). The frame address is read inline (`__builtin_frame_address(0)`
in the walker's own frame) instead of through the `noinline` wrapper — the
walker's frame is the one the next recursion level is added to — and a
platform whose probe answered nothing once does not get asked again
(`probe_failed`). `eval_into` runs its check once per call instead of once
per loop pass: the `continue` arms reuse the same native frame, and
everything they evaluate goes through a nested `evaluate` that is checked at
its own entry.

## Verification

Baseline: the engine built from `03dbc40f` (then `main`, before this branch's
source change), kept at `/tmp/litebird-1194-base`. Node `v22.22.3`. All runs
on this 2-vCPU host; the row's standing note is that every number here moves
±20% run to run.

- **Self-noise** (the final binary against itself, 7 cases, 11 interleaved
  reps, two runs): per case `0.97×–1.01×`, totals `1.00×` / `1.00×`.
- **Focused 31-rep `call` batches** (`--only call --reps 31`, four of them):
  **`1.06×`, `1.08×`, `1.09×`, `1.08×`**; ratios to Node `14.3×–15.2×`.
- **Full 7-case runs, 11 reps each, two of them:**
  - `call`: **451.4 → 416.9 ms (`1.08×`)** and **488.0 → 457.9 ms (`1.07×`)**
  - `recursion`: **48.2 → 44.4 ms (`1.09×`)** and **55.6 → 50.6 ms (`1.10×`)**
  - `method`: **373.4 → 370.7 ms (`1.01×`)** and **372.9 → 366.3 ms (`1.02×`)**
  - `global`, `loop`, `property`, `array`: `0.95×–1.01×` (within the noise
    the self-noise run shows)
  - `total`: **2283.2 → 2258.0 ms (`1.01×`)** and **2413.3 → 2409.7 ms
    (`1.00×`)**
- **Native recursion depth** (`d(n) = 1 + d(n-1)` counted from inside,
  `e(n) = e(n+1)` likewise): base `186,539` / `14,764`, this source
  `186,541` / `14,762` — unchanged within measurement jitter.
- **Semantics:** whole test262 (`tools/conformance/run_test262.py --binary
  before=… --binary now=…`, commit `2e58f87d8350`): `15,453` pass / `233`
  fail on both, **0 pass in now and not in before; 0 pass in before and not
  in now**. `make -j2 test` `1084/1084` + cross-origin `114/114`;
  `make js-conformance` `1154/1158`; `make dom-conformance` `678/678`;
  `make url-conformance` `1188/1188`. (`make xml-conformance` needs the W3C
  zip from `www.w3.org`, which this sandbox cannot fetch; CI runs it.)
- **Suite and its mutations** (`tests/suites/1194-kept-frames-keep-their-names.cpp`,
  `kept_frames_keep_their_names_and_stack_bounds`): the suite covers
  sequential same-function reuse at 0–5 arguments, sloppy and strict `this`
  interleaved 400 calls deep, duplicate sloppy parameters, a parameter named
  like its own `var`, two same-shaped functions of different nodes
  interleaved, a wide frame followed by the very next narrow call whose stale
  slot would shadow a global, `fib` recursion holding two live frames, a
  sloppy direct `eval` that adds a binding (with a strict frame parked right
  before it, so the eval's sloppiness comes from the call and not the pool),
  an eval binding deleted again, mapped `arguments` writes and deletes across
  reused frames, 150 escaping closures each keeping their own `a`, `with` and
  `catch` in the body, derived constructors (including TDZ before `super()`
  and a constructor that only sometimes calls `super`), arrows, an
  18-binding frame over the pool cap, two `new Function` instances of the
  same source, arity churn, deep recursion with RangeError recovery, deep
  *expression* nesting refused as a RangeError, generators interleaved with
  plain calls, and two alive-cell checks.

  Mutations, each rebuilt and run against the suite (all four on this base):

  | Mutation | Result |
  |---|---|
  | pooled frame keeps its values (`clear_for_pool` value reset dropped) | **killed** — the alive-cell check (section 20) fails: the churned frame pins its last occupant's objects |
  | `stack_is_exhausted` answers false always | **killed** — deep expression nesting (no call-depth counter behind it) dies on the native stack |
  | the floor cache answers the stack top instead of the floor | **killed** — `rec(2000)` throws a bogus RangeError |
  | `FrameBinder::put` skips the name re-check | **killed** — duplicate sloppy parameters answer `1`, not `2` |
  | `frame_reusable` drops the owner check | survives — unobservable by construction: `frame_done` erases any slot the call did not write before the body runs, so a wrongly taken frame is normalised to the right shape; the owner check only decides whether the binder or `define_fresh` does the writing |
  | `adopt_frame_for_reuse` skips the `strict_mode` write | survives — a fixed point: the write only runs on a same-owner reuse, and a node's strictness is the same every call |
  | `frame_done` skips the tail erase | survives — the owner and shape gates already refuse every reshaped frame, so the erase never fires; it is kept as the guarantee that backs the two above |

## Suite

`tests/suites/1194-kept-frames-keep-their-names.cpp`
(`kept_frames_keep_their_names_and_stack_bounds`), 20 sections as listed
above; green with this source, and every mutation result above was taken
with the suite as it stands. ASan+UBSan on the suite:
`make -j1 asan-suite SUITE=tests/suites/1194-kept-frames-keep-their-names.cpp`
passed cleanly (`ASAN-SUITE-OK`), and `build-asan` was removed afterwards.

## Still open (row 110)

What the row still names, after this phase:

- reading and writing bindings still walks linear name bindings per access —
  the row says closing the remaining gap needs slot-indexed bindings or the
  bytecode VM, and this phase deliberately did not start either;
- `EnvScope` still updates the active scope stack per call (two pushes and
  pops per simple call; the stack is what native code mid-call resolves
  names against, so it is not obviously droppable);
- `JsValue::set_property`'s exotic-branch cost stands as the row words it;
  the writes the bench makes go through the plain paths, and no
  `std::function`-per-write showed in the profile of the focused cases;
- the call is still ~420–460 ns (`14–15×` Node on the focused batches).
