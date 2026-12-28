# Finding 792 — a JsValue in a std::function roots what it captures

**Severity:** high — every occurrence is a permanent root. The collector's
root test is `cell->handle_count != cell->gc_seen`: `handle_count` counts
live `JsValue` copies (including the one inside a lambda), `gc_seen` counts
references the collector can find (cells, scopes, property tables,
`Extra::captured`). A capture inside a `std::function` raises the first and
never the second, so the value is marked for as long as the function value
lives — and a function stored on the object it captures is a cycle that
outlives the program's interest in either.

**Found by:** re-running the GC audit row's Phase 363 static audit after
Phase 765 showed its claim false (`ev_ref` in `attach_event_methods` had
leaked since Phase 40), with a tool written to make the audit repeatable:
`tools/conformance/native_capture_audit.py`.

## What was wrong

Three `make_native_function` sites kept a `JsValue` in the lambda with no
`set_payload_captured` registration:

- **`js_bind_this` (`src/js/JsOps.cpp`)** captured `[fn, receiver]`. The VM's
  `OpGetProperty` wraps *every* function-valued property read with it, so
  `o.g = o.f` stores the wrapper as a property of the receiver the wrapper
  captures. The receiver roots the wrapper (its property), the wrapper roots
  the receiver (the invisible copy), and both outlive the script's last
  reference. Measured: **one cell per iteration** — 200 cells at 200
  iterations, 2,000 at 2,000, flat at 0 on the tree-walker, which never
  wrapped the read.
- **The VM's Map `set` and Set `add` (`src/js/VM.cpp`)** captured
  `[map_inst]` / `[set_inst]` — the instance they are methods of. The row
  recorded these as sharing a lifetime "by construction"; sharing a lifetime
  is the leak. They are unreachable through `eval_bytecode` (it installs the
  interpreter's constructors over the VM's before any script runs), so the
  fix is static hygiene rather than a measured residue: the audit reads zero,
  and a future entry point that runs the VM's own builtins cannot inherit the
  cycle.

The registered pattern (Phase 168's `bind`, Phase 765's `preventDefault`)
keeps **no** `JsValue` in the lambda: the values live only in
`Extra::captured`, where `count_value` counts them (`gc_seen` matches
`handle_count`), and the lambda reads them at call time with
`JsValue::current_captured()`.

## What it took

1. **The audit tool**, which flags a site when a capture names a variable
   declared `JsValue` and no `set_payload_captured` follows. Pre-fix: three
   violations (`JsOps.cpp:958`, `VM.cpp:331`, `VM.cpp:411`). Post-fix: clean
   over 224 files. Its docstring records what it deliberately does not check:
   queued tasks and pending timers (temporary ownership, answered by Phase
   363), `auto`-declared captures (a static name audit cannot see through
   `auto`), and by-reference captures of locals (a lifetime bug, not a root
   bug — `Worker.cpp`'s `[&worker_listeners]` is the standing example).

2. **`js_bind_this` rewritten** to the payload pattern:
   `bound.set_payload_captured({fn, receiver})`, lambda reads
   `current_captured()`.

3. **The call context the pattern depends on.** `current_captured()` reads
   `t_call_context.captured`, which a `CallContextScope` sets — and every
   call path creates that scope through `JsValue::call_with_this` *except the
   VM's `OpCall`*, which invoked `callee.native_function()(args)` directly.
   The previous call's context therefore stood during a VM native call: Phase
   168's `bind` called through the VM read a stale or empty capture vector
   (the suite's `f.bind({x: 5})` assert fails before this fix), and this
   phase's wrapper would have read the same. `OpCall` now goes through
   `call_with_this` (with an undefined `this` — the VM has no receiver
   operand; methods arrive pre-bound). `new F()` still compiles to a plain
   call, so `is_construct` stays false there: unchanged behaviour, and a
   separate gap (see the phase write-up).

## The tell

Two sizes, never the bottom of a loop: the same shape at 200 and 2,000
iterations. A leak grows with the loop, a queue does not, and a baseline
taken over the page's own pending work drains negative — the suite settles
with a throwaway script first, which is why its post-fix print is
`vm 0 -> 0 cells` rather than an unsigned underflow. The tree-walker runs
the same shape as the control: `0 -> 0` before the fix and after, which
places the residue on the VM's wrapper and not on the shape.
