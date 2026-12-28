# Phase 1530 — a call runs in the realm of the function it calls

**Phase 1530** ([task](../tasks/1530-an-error-a-built-in-throws-belongs-to-the-built-ins-realm.md),
finding [1530](../findings/1530-the-realm-a-call-ran-in-was-whichever-ran-last.md))
makes §9.4's *current Realm Record* follow the call: the function whose code
is running is the realm for as long as it runs, and the realm that was
current before the call is current again when it returns. Four test262 tests
in the graded set at `2e58f87d8350` were failing on it, two in each
direction, and they are the two halves of the same sentence.

## What was wrong

An error the engine makes was put in `JsIntrinsics::get()` — the thread's
current realm — and that was whichever realm had run last:

- **A built-in did not make its own realm current.** Calling a frame's
  `Function.prototype.apply` from a page left the page's realm current, so
  the `TypeError` its steps throw (§20.2.3.1 step 2 for a `this` that is not
  callable, §7.3.18 step 2 for an `argArray` that is not an object) was the
  page's. test262's `apply/this-not-callable-realm.js` and
  `apply/argarray-not-object-realm.js` ask for the frame's, because the
  built-in's steps run in the realm the built-in belongs to (§10.2.4
  `[[Realm]]`).
- **A script function's realm was never given back.** `prepare_sync_call`
  and `invoke_sync_function` did `JsIntrinsics::set_current(m_realm.get())`
  on the way in and nothing on the way out, so after a frame's constructor
  returned, the frame was still current. The two steps `[[Construct]]` runs
  *after* the body — refusing a derived constructor that returned something
  other than an object or undefined, reading a `this` binding nobody
  initialized (§8.1.1.3.4 step 3) — then made the frame's error, where
  test262's `derived-return-val-realm.js` and
  `derived-this-uninitialized-realm.js` ask for the caller's.

Both were visible from a page, and only when two realms are in play, so
nothing in the engine's own corpora had asked.

## What changed

- **`CallRealmScope`** (`include/litebird/js/JsOps.hpp`, `src/js/JsOps.cpp`)
  is the whole of §9.4 for a call: on entry it remembers the current realm
  and makes the callee's current; in its destructor it puts the caller's
  back. Every entry point of a call in `src/js/JsValue.cpp` —
  `call_with_this`, `construct`, `construct_as_super`, `construct_for` —
  opens one on `function_realm()` (the `[[Realm]]` Phase 1330 recorded).
  Restoring in the destructor and not at each `return` is what makes it hold
  while a throw is in flight: the engine's errors are made on the way out of
  the C++ stack, and they belong to the realm current at the throw site.
- **`JsIntrinsics::current()`** answers the thread's realm without making and
  installing the default one, which `get()` does — a call has to be able to
  ask before there is a realm at all.
- **`js_caller_realm()`** is the realm the innermost call will give back,
  kept beside the current one by the same scope. A step that belongs to the
  caller's realm can name it while the callee's is current.
- **`js_throw_error_in_realm(kind, message, realm)`**, and `js_make_error`
  taking a realm, make the two `[[Construct]]` steps after the body throw
  theirs: `finalize_derived_constructor` (`src/js/JsEval.cpp`) passes
  `js_caller_realm()`. The body's own ReferenceError for an uninitialized
  `this` is a different one and stays in the realm the body runs in
  (`throw_tdz_error`).

## Verified

The probe on the branch point `9142b32` and on this tree, both realms in a
page with an `<iframe>`:

```
apply-non-callable: isOther: false isMine: true   ->   isOther: true  isMine: false
apply-argarray:     isOther: false isMine: true   ->   isOther: true  isMine: false
derived-return:     isOther: true  isMine: false  ->   isOther: false isMine: true
derived-this:       isOther: true  isMine: false  ->   isOther: false isMine: true
```

- `python3 tools/conformance/run_test262.py` over the graded set (21 default
  directories, `2e58f87d8350`, 15,686 tests): **15,639 → 15,643, four
  gained, none lost**. The four are exactly the tests above:
  `Function/internals/Construct/derived-return-val-realm.js`,
  `derived-this-uninitialized-realm.js`,
  `Function/prototype/apply/argarray-not-object-realm.js` and
  `this-not-callable-realm.js`.
- The two directories alone: `python3 tools/conformance/run_test262.py
  built-ins/Function/internals/Construct built-ins/Function/prototype/apply`
  is **54 of 54**.
- `tests/suites/1530-an-error-a-built-in-throws-is-its-own-realms.cpp` holds
  the six answers of that shape — the two built-in errors, the two
  `[[Construct]]` errors, the realm a call leaves behind, and the same-realm
  answers that must not move.
- **`make test`: 1,313 suites, all pass.** The suite that made this phase
  look again is the one it nearly broke: `iframe_sandbox_origin_isolation_and_postmessage`
  (phase 42). A DOM operation asks *whose call this is* through
  `caller_intrinsics_slot()`, and `make_function` filled that slot from
  `JsIntrinsics::get()` — the realm current when the call entered, which
  before this phase was the caller's and is now the callee's. It is
  `js_caller_realm()` now, so `postMessage`'s `source` and a reaction's
  initiator still name the realm that called. The whole-run number is the
  proof that no other DOM path depended on the old answer.
- **`make wpt`: 19,006 of 20,137 subtests, 1,131 listed, 0 not listed** — the
  same numbers as the branch point. The second thing the guard broke was
  here: an uncaught error's global is the one of the realm whose code raised
  it (HTML's "report an exception"), and `handle_uncaught` asked
  `JsIntrinsics::get()` — the realm the stack had already been unwound *to*,
  the caller's, which before this phase was still the callee's. A listener of
  a removed iframe that threw then reported itself to the page and made a
  subtest of `dom/events/event-listener-not-fully-active-callback.html`,
  which had none, a harness error. `JsThrow` carries the realm it was raised
  in now, `js_capture_throw` hands it out, and the report names the realm that
  threw: the file is 4 of 4 again, and nothing else moved.

## A realm pointer is not a realm

Three things this phase added hold a `JsIntrinsics*` past the call that gave
it to them: the caller an entry point remembers (`js_caller_realm()`), the
realm an error was raised in (`JsThrow::realm`), and the realm
`finalize_derived_constructor` makes its two errors in. A realm's intrinsics
are freed with its interpreter, and a pointer to them outlives it — the
sanitizer found it in 1,345 (`both_contexts_set_line_dashes`), a read of a
freed `JsIntrinsics` in `js_make_bare_error` reached from a canvas method
whose caller was a frame that had gone. A raw pointer has no `alive` flag, so
there is one now, kept where the intrinsics are made and freed:
`js_intrinsics_alive`. It is asked at the three places that could hand a dead
realm on — `js_make_bare_error` (every error passes it, and a dead realm's
`error_protos` cannot be read), `make_function`'s remembered caller, and
`handle_uncaught` — and the current realm stands in, which is what a null
realm has always meant. The fourth place was the one that mattered most and
the one a first pass missed (Pipit, on the lot that failed a second time): a
`CallRealmScope` *makes* its realm current, so a value of a realm that is gone
— a `setLineDash` a page saved from a frame, called after that frame's page
was destroyed — put the freed intrinsics back into `t_current_realm`, and
`js_make_error(…, nullptr)` then read them through `JsIntrinsics::get()`. The
scope asks before it sets, and so does `make_function`. Reading is a scan of
64 atomic slots, not a lock: this is on the path of every call.

## Not in this phase

- **The mirror: a native called *from* another realm.** The page's
  `JSON.parse`, `Object.assign` and `Array.prototype.push` throw the frame's
  error when a frame's code calls them, where the standard names the page's.
  It is older than this phase and the same on the branch point and here,
  measured with the same iframe; the probe that rules out a wrapper (a `Map`
  keyed by the page's `Function.prototype.apply` finds it from inside the
  frame) and what to print next are in
  [its task](../tasks/1530-a-native-called-from-another-realm-runs-in-the-callers.md).
  What this phase fixed is the direction the four test262 tests ask for.
- **The realm a *job* runs in.** A promise reaction, a timeout and a frame
  callback run outside any call, and `JsIntrinsics::get()` is whatever the
  last call left — which this phase has made the caller's realm, but a
  realm's own job queue still has no record of the realm the job was queued
  in.
- **The realm a *generator* resumes in.** `Generator.cpp` resumption does not
  go through `JsValue::call_with_this`, so a resumed body's realm is still
  the resumer's.
- **`eval` and the dynamic function constructors.** `Function` sets the
  current realm itself while it parses (Phase 1330), and `eval` ran in the
  realm of the code that called it before this phase and still does.
- The other 43 failures of the graded set are untouched: `SharedArrayBuffer`
  (#1376), the class-syntax and class-field families (#1510, #1512), the
  proxy own-keys order of object rest/spread, and the six tail-call tests.
