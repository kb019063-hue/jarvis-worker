# An ignored rejection is a report, not a script failure

**`js_report_unhandled_rejection` increments the same counter as an
uncaught exception, and `--run-js`/`--run-script` exit nonzero on that
counter, so a script that ends with a rejected promise nobody handled
is a failure here where every host test262 runs on lets the script
complete.** The report itself is right and stays: it prints
`Uncaught (in promise) …` to the diagnostic stream (suites 269/816 pin
the wording) and `js_uncaught_error_count` keeps counting it (suite
522 reads that count). What is wrong is only the exit status sharing
it: an unhandled rejection is not an uncaught exception — the script
ran to completion, the rejection is a host report about a promise,
and in a page it is the `unhandledrejection` event, not a load
failure.

Measured on the pinned test262 (2e58f87d8350), `built-ins/Promise`
(outside the graded directories): 25 failures, every one of them the
exit status. The combinator close cases (`all`/`allSettled`/`race`
`invoke-*-error-close`, `iter-*-err-no-close`,
`capability-resolve-throws-no-close`) assert correctly already —
`js_iterate` closes on a callback throw (the resolve and `then`
invocation errors) and not on a step error, which is the standard's
matrix — and the rest (`any/ctx-ctor`, `reject/ctx-ctor`,
`resolve/arg-uniq-ctor`, `finally` species, `then` rxn-handler) assert
correctly too; what they share is a result promise nobody catches,
whose rejection then fails the whole run. Chromium 158 probed for the
close matrix (resolve throws closes, `return()`'s own error does not
replace the pending one, step errors and finish errors do not close,
a throwing `then` getter closes): identical answers, before and
after.

## Files

`src/js/JsOps.cpp` + `include/litebird/js/JsOps.hpp` (the exception
reports increment a second counter; `js_uncaught_error_count` remains
the total both kinds are counted in, `js_uncaught_exception_count` is
the exception-only count), `src/main.cpp` (`--run-js` and
`--run-script` exit on the exception count), `tests/suites/1535-an-ignored-rejection-is-a-report-not-a-failure.cpp`
(the split, and the close matrix pinned so the already-correct
behaviour is measured rather than assumed)

## Described in

Phase 1535 / finding 1535; ECMA-262 §27.2.4.1/27.2.4.2/27.2.4.3/27.2.4.5
the combinators, §27.2.1.3 `PromiseReactionJob` (host reporting of
unhandled rejections is host-defined; the script completion is not
abrupt); test262 `built-ins/Promise/{all,allSettled,any,race,resolve,reject,prototype}`
at the pinned commit. Suites 269/816 (report wording), 522 (report
count) for the contracts that stay.
