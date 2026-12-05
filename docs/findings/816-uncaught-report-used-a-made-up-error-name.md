# Finding 816 — the uncaught report described a made-up `Error`

The 12 test262 failures in the line-terminator and Annex B comment tests all had the same report: `Uncaught Error: ...`. The test was not failing on its subject. Its `Test262Error` helper is a plain object with a custom `toString` and no `name`; the runner accepts a negative test only when the output includes its expected error type, so the report turned a valid expected throw into a conformance failure.

The report path in `js_describe_thrown` read `name` and `message` as raw data properties to avoid script execution. That is useful for embedding a value in an engine-generated TypeError, but it is not `String(value)`: when it found `message` without `name`, it supplied `Error` itself. It also could not observe the test harness's custom `toString`.

## What changed

Only the uncaught-output boundary now uses JavaScript string conversion. This lets `Test262Error.prototype.toString` describe the thrown value just as it does inside a `catch`, and it follows the ordinary object conversion for other values. The safe, non-executing `js_describe_thrown` remains in use for contextual messages across the engine; changing it would run user code in places that construct errors. The report roots the object while calling its conversion and catches conversion failures, falling back to the inert description so a second exception cannot replace the one being reported. The terminal sanitizer still filters the final text.

## Measurement

The focused suite records the chosen boundary:

- custom `toString`: `Uncaught Test262Error: boom`;
- native TypeError: `Uncaught TypeError: native failure`;
- a plain `{name, message}` object: `Uncaught [object Object]`;
- a rejected promise with a custom stringifier: `Uncaught (in promise) rejection reason`;
- a stringifier that throws: the reporter remains safe and falls back to `Uncaught [object Object]`.

After the change, the pinned runner reports **49/49** passing tests across `language/line-terminators` and `annexB/language/comments`; the 12 named cases now pass without changing the runner's rule for negative tests. The targeted C++ suite and the existing terminal-safety suite pass as well.
