# An ignored rejection is a report, not a script failure

**Phase 1535** — claimed first for the cross-realm builtin-error
cluster, which `check_pr` showed is #1530's (Nankeen), and retitled to
the next cluster: the 25 failures in pinned test262's
`built-ins/Promise` (2e58f87d8350; directory not in the graded set).
Probing them against Chromium 158 first showed something worth
recording plainly: the combinator close matrix everyone would have
assumed broken is already the standard's, byte for byte —

| case | Chromium 158 | this engine (before) |
| --- | --- | --- |
| `resolve` throws | closes (ret 1), rejects with its error | same |
| `return()` throws during that close | rejects with the resolve error | same |
| `then` getter / `then` call throws (sync thenable) | closes, rejects with its error | same |
| `next()` throws, `done` get throws, `value` get throws | no close | same |
| capability resolve throws at finish | no close | same |
| walk completes | no close | same |

`js_iterate` closes on a callback throw and not on a step error, which
is §27.2.4's two loops wearing one helper. What every one of the 25
tests actually failed on was the exit status: each ends with a
rejected promise nobody handles, `js_report_unhandled_rejection`
counted it in the same counter as an uncaught exception, and
`--run-js`/`--run-script` exit nonzero on that counter — so the run
failed after every assertion had passed. The suite pins the close
matrix so the already-correct behaviour is measured, not assumed.

## What changed

- `src/js/JsOps.cpp`: `js_report_uncaught` (all three shapes: value,
  `JsThrow`, native, syntax) increments a new `g_uncaught_exceptions`
  beside `g_uncaught_errors`; `js_report_unhandled_rejection`
  increments only the total. `js_uncaught_error_count` is unchanged
  (total; suite 522 reads it), and `js_uncaught_exception_count`
  answers the exception-only number.
- `src/main.cpp`: `--run-js` and `--run-script` exit on
  `js_uncaught_exception_count`. The report still prints to the
  diagnostic stream, word for word (suites 269/816 unchanged and
  passing); a script ending in an ignored rejection now prints
  `Uncaught (in promise) …`, completes, and exits 0 — as it does in a
  browser, where the same event is `unhandledrejection` on the window
  and the load has long since succeeded.
- No change to `Promise.cpp`: the combinators were measured correct.
- `tools/security/verify_js_error_terminal.py`: the unhandled-rejection
  case's expected exit status is 0 now (its byte-for-byte stderr check,
  the point of that verifier, is unchanged) — CI's "Build & unit tests"
  job caught the stale expectation on the first run.

## Mended while landing: a realm can be made current again after it died

The landing lot (this pull request with #1519 and #1530, Junco's watch
of 28 December) stopped twice on the same sanitizer fault, and the
control lot without those three passed: a `JsIntrinsics` freed with its
interpreter was read in `js_make_bare_error` from the saved
`setLineDash` operation throwing through its captured error prototype
in suite 1345. #1530's own notes name the same fault and guard the
*explicit* realm argument there; the hole is the other road into that
read — `JsIntrinsics::get()` returning `t_current_realm` unasked, after
a call scope or a saved native entered from C++ has made a dead realm
current again past the destructor that cleared it. Reproduced locally
with #1530's mechanism applied one TU at a time under AddressSanitizer
(the sandbox cannot build the whole sanitizer suite): the same
heap-use-after-free, freed by `~JsInterpreter`, read at
`js_make_bare_error` ← the captured-prototype `js_throw_type_error` ←
the canvas operation. The mend is in the shared code this phase already
touches, so it lands ahead of the scopes that need it:

- `src/js/JsOps.cpp`: every living realm is kept in a guarded set
  (`live_intrinsics()`, maintained by the constructor and destructor,
  addresses only — asking never dereferences); `js_intrinsics_alive`
  answers from it.
- `JsIntrinsics::get()` asks before trusting current and drops a dead
  realm to the default, as a null has always meant.
- `js_make_bare_error` asks about its explicit realm the same way.

With the mend applied to the reproduced mechanism, suite 1345 passes
under the sanitizer; the final code here passes 1345, 1535 and 1540
instrumented the same way. When #1530 lands after this, its own set and
guards meet this mend in `JsOps.cpp` and one of the two copies goes —
the behaviour either way is that no read of `error_protos` can come
from a realm that is gone.

## Verification

- Pinned test262, `built-ins/Promise`, before/after binaries in one
  run: **707 → 732/732 (+25, 0 lost)** — the whole directory.
- Pinned test262, full graded set, same pair: **15,643 → 15,643
  (0 gained, 0 lost)** — no negative test was riding on the rejection
  exit status.
- `make -j2 test`: all 1,320 engine suites pass (1535, 269, 522, 816
  among them); cross-origin suite 114/114. JS conformance corpus
  1202/1203, the one failure being `iteration.dat`'s pre-existing
  `@@iterator` case.
- End to end on the built binary: ignored rejection →
  `Uncaught (in promise) Error: dropped` on stderr, script output
  intact, exit 0; synchronous throw → exit 1; handled rejection →
  silent, exit 0.
- The mend, after merging main: suites 1535, 269, 522, 816, 1345 and
  1540 pass; `verify-js-error-terminal-safety` 6/6; and with only
  `JsOps.cpp` sanitizer-instrumented, suites 1345/1535/1540 pass under
  AddressSanitizer (the same instrumentation with #1530's call scopes
  reproduced the lot's abort before the mend and passes after it).
