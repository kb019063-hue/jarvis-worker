# Phase 816 — uncaught reports stringify the value that was thrown

The report for an uncaught value was not the value's string representation. `js_describe_thrown` read `name` and `message` without running script, invented the name `Error` when an object had a message but no name, and ignored a custom `toString`. The test262 harness's ordinary `Test262Error` therefore appeared as `Uncaught Error: boom` instead of `Test262Error: boom`; its negative tests were counted as engine failures because the runner could not find the expected name in the diagnostic.

Uncaught reports now use the value's JavaScript string conversion. The conversion runs only at the host reporting boundary; `js_describe_thrown` remains the inert formatter for contextual engine messages, where running user code would be unsafe. The object is held as a GC root while its `toString` runs. If conversion throws, the reporter falls back to the inert description and still reports the original uncaught value. Terminal filtering remains at the output boundary, after conversion.

The same reporting path is used for unhandled promise rejections. A native `TypeError` still reports `TypeError: native failure`, a plain object with `name` and `message` but no custom conversion reports `[object Object]`, and a `Test262Error` with its custom `toString` reports `Test262Error: boom`.

## Verification

`tests/suites/816-uncaught-thrown-object-report.cpp` covers custom conversion (and that it runs once), native errors, a plain object, an unhandled rejection, and a conversion that throws. The focused suite passes. The test262 runner was not weakened or changed: it still requires a failing run whose output names the expected error. On the pinned test262 corpus, all 49 tests under `language/line-terminators` and `annexB/language/comments` pass, including the twelve cases recorded by the task. The existing terminal-diagnostic suite also passes with filtering unchanged.
