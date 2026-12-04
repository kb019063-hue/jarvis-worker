# Phase 792 — native-function captures travel through the payload

The GC audit row ("GC leak audit & native-capture tracing") has carried since
Phase 363 the claim that its static audit was done: of 181
`make_native_function` sites, every by-value `JsValue` capture goes through
`set_payload_captured` except `map_inst`/`set_inst` in `src/js/VM.cpp`, "where
the captured instance and its accessor are built together and share a lifetime
by construction". Phase 765 falsified the first half — `ev_ref` in
`attach_event_methods` had captured the event by value since Phase 40 and
leaked a whole reply-message graph (629 rooted cells), fixed there by
`set_payload_captured` plus `JsValue::current_captured()`. This phase re-runs
the audit with a tool that can be run again, finds the claim still false at
three sites, and fixes all three.

## What changed

1. **`tools/conformance/native_capture_audit.py` (new).** Scans every
   `make_native_function([...])` site in `src/` and `include/` (187 sites with
   a capture bracket, 153 with non-empty captures, across 10 files) and fails
   when a capture names a variable declared as `JsValue` without a
   `set_payload_captured` call right after the function is built. It states
   its own boundaries: queued tasks and pending timers are temporary ownership
   by design (the row's Phase 363 answer), `auto`-declared captures are beyond
   a static name-based audit, and by-reference captures of locals are a
   lifetime bug rather than a root bug. Pre-fix it reports exactly three
   violations; post-fix, clean.

2. **`src/js/JsOps.cpp` — `js_bind_this`.** It captured `[fn, receiver]` by
   value inside the `std::function`, and the VM's `OpGetProperty` wraps
   *every* function-valued property read with it, so `o.g = o.f` stores the
   wrapper on the receiver it captures: one cell per iteration, rooted for
   ever. The captures now travel through `set_payload_captured({fn, receiver})`
   and are read with `JsValue::current_captured()` at call time — the Phase
   168 / Phase 765 pattern.

3. **`src/js/VM.cpp` — `OpCall` establishes the call context.** The payload
   pattern reads `current_captured()`, which is only valid inside a
   `CallContextScope`; every other call path reaches a native through
   `JsValue::call_with_this`, but the VM's `OpCall` invoked the
   `std::function` directly and left the previous call's context standing.
   That was already a defect for Phase 168's `bind` called through the VM
   (it read a stale or empty capture vector — the suite fails this before the
   fix), and it would have made this phase's wrapper read captures that were
   not its own. `OpCall` now goes through `call_with_this`, which also gives
   native calls the stack-exhaustion check every other path has.

4. **`src/js/VM.cpp` — the Map `set` and Set `add` exceptions.** Both
   captured the instance they are methods of (`[map_inst]`, `[set_inst]`).
   "Share a lifetime by construction" describes the defect rather than
   excusing it: a method that lives on the instance and captures the instance
   is a cycle neither side can drop, and the root test
   (`handle_count != gc_seen`) marks the receiver for ever. Both now read the
   instance from the payload. These two are unreachable through
   `eval_bytecode` — it installs the interpreter's own constructors over the
   VM's before any script runs — so the fix is static hygiene: the audit
   reads zero, and the code cannot leak if a future entry point runs the VM's
   own builtins.

5. **`tests/suites/792-a-bound-property-read-does-not-root-its-receiver.cpp`
   (new).** Measures the `o.g = o.f` shape at two sizes (200 and 2000
   iterations) on the VM and on the tree-walker, after a settling script so
   the baseline is not taken over the page's own pending queue. Before the
   fix: **vm 200 → 2000 cells (exactly one per iteration), tree-walker 0 →
   0**. After: **0 → 0 on both paths**. The suite also pins that the wrapper
   still binds the receiver on both paths and that `f.bind({x: 5})` returns 5
   when called through the VM — the call-context half of the fix.

## Discovered here, not fixed here

- **The bytecode compiler compiles `new F()` to a plain call**
  (`BytecodeCompiler.cpp`, `NewExpr` → `OpCall`), and `OpCall` never
  establishes construct context, so a constructor that checks
  `current_is_construct()` throws `Constructor Map requires 'new'` when the
  VM runs `new Map()`. The VM's own Map/Set constructors did not check, but
  they are unreachable through `eval_bytecode` anyway. Construct semantics
  for the VM (opcode, `new.target`, derived classes) is its own work; the
  agreement corpus does not yet contain a `new Map()` case that would show
  the disagreement.
- **Property getters are invoked raw** in `JsValue.cpp` (`native_function()({})`
  with no call context). No getter reads payload captures today, so nothing
  leaks; the same `call_with_this` treatment would remove the stale-context
  class in one more place.

## Verification

- `python3 tools/conformance/native_capture_audit.py` → clean (224 files).
- `make suite SUITE=tests/suites/792-a-bound-property-read-does-not-root-its-receiver.cpp`
  → passes; residue print `vm 0 -> 0 cells, tree-walker 0 -> 0 cells`.
- The same suite with the `src/` fixes stashed → residue print
  `vm 200 -> 2000 cells, tree-walker 0 -> 0 cells`, then the bind assert
  fails on the stale call context.
- Full `./build/test_suite` → **796/796**.
- `python3 tools/ci/check_docs.py --base origin/main` → 0 failures.
