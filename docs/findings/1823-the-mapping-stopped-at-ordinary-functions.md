# Finding 1823 — The mapping stopped at ordinary functions

**Severity:** conformance: a generator's or async function's parameters and
its `arguments` object disagreed with each other, in both directions, where
the standard says they are one storage (§10.4.4.7). No memory unsafety:
the unmapped object is a snapshot, so every use answered a stale value
rather than a wrong object's.

`make_arguments_object` in `src/js/JsEval.cpp` created the mapped arguments
exotic only for a function that was not an arrow, not a method, **not a
generator and not async**. The generator/async exclusion has no basis in
the instantiation steps and no effect the code needed:

- For simple parameters — the only case mapping applies to — there are no
  parameter expressions, so `prepare_function_env` binds the parameters in
  the same environment the `arguments` binding was made in, on every call
  path. The mapped exotic's environment argument was already the right one.
- The exotic holds that environment by `shared_ptr`; a generator frame and
  an async continuation hold the execution environment the same way, and
  the environment pool recycles only a sole-owned environment. Mapping
  could not resurrect a released frame or dangle.

What it cost was two test262 cases (`formal-parameters-after-reassignment-
non-strict`, `evaluation-mapped-arguments`) and every program of the shape
`arguments[0] = x; yield a` in a generator — answered with the argument as
passed (23) where the standard and Node answer the write (32). Phase 1823
removes the two words from the condition; arrows and methods keep their
unmapped objects, strict and non-simple functions keep theirs, and the
suite pins all three as controls. Evidence: whole graded test262 set
42,363 → 42,365, 0 lost.
