# The uncaught report of a thrown object never asks its `toString`, since Phase 816

**The uncaught report of a thrown object never asks its `toString`, measured at Phase 782 on 4 December 2026** ([finding 782](../findings/782-two-failures-the-engine-never-had.md) is about the runner that found it, not about this): a throw whose value is an object that is not an `Error` is reported by its `[[Prototype]]`'s `name` and `message` — `js_describe_thrown` in `src/js/JsOps.cpp` looks those two properties up — and never by `String(value)`. A script that throws `{ toString() { return "MyKind: detail" } }`, or a constructor with a `toString` and no `name`, has its `toString` ignored:

```
function Test262Error(m) { this.message = m || ""; }
Test262Error.prototype.toString = function () { return "Test262Error: " + m; };
throw new Test262Error("boom");
        engine: Uncaught Error: boom
        Node under a handler: String(e) === "Test262Error: boom"
```

(Node run without a handler prints its own source excerpt rather than a
`String(value)` line, so the comparison above is made through a `catch`.)

The twelve test262 cases below turn on this *only* because a test's pass condition is "the run fails and names the expected error", which reads the report. `Test262Error` is a plain constructor with **no `name`** property (`harness/sta.js` gives it only a `toString`), so every negative test that throws one and expects to see `Test262Error` is charged as a failure for a reason that is not its subject.

**Twelve tests** in the whole suite and **seven** in the default directories fail on nothing else:

```
language/line-terminators/comment-single-{lf,ls,ps,cr}.js
language/line-terminators/comment-multi-{lf,ls,ps}.js
annexB/language/comments/single-line-html-close*.js   (5)
```

**Done in Phase 816:** uncaught reports use the thrown value's ECMAScript string conversion. The choice is observable shell output, not a change to the thrown value or to contextual error messages: `js_describe_thrown` remains the inert formatter used when an engine error embeds another value. A custom `toString` can now describe `Test262Error` as the test262 harness expects; an ordinary object with only `name` and `message` is no longer mislabeled as an `Error`; native `Error` subclasses retain their names and messages. If a user-defined conversion itself throws, the report falls back to the safe inert description rather than replacing the original error. The thrown object is rooted across that conversion.

The focused suite checks custom and failing stringifiers, plain objects, native errors and unhandled rejections. The two test262 directories named above now pass all 49 cases on the pinned corpus; the twelve failures recorded here were all in the named line-terminator cases.

## Files

`src/js/JsOps.cpp` (`js_describe_thrown`), `tools/conformance/run_test262.py` (the negative-test condition, which reads the report), `tests/suites/`

## Described in

ECMA-262 §20.5.3.4 (`Error.prototype.toString`) is what a report is *modelled* on; the report itself is the shell's, and nothing in the standard constrains it. `harness/sta.js` of test262 for `Test262Error`'s shape.

## Note

**A test's pass condition can read the engine's diagnostics, and then a diagnostic defect looks like twelve semantic ones.** These twelve were indistinguishable, in the total, from twelve real failures — and each one failed with the *same* message, which is the tell that the reason is shared.
