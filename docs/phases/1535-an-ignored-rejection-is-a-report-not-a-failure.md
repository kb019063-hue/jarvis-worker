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
