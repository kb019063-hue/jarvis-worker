# A clone refusal quotes the engine's description of a function where Node's quotes V8's

`structuredClone(function () {})` and `postMessage(function () {})` refuse with
the value's description in Node v22.22.3: `function(){} could not be cloned.`,
which is V8's description of the function — the source text, body included.
The engine answers `a function could not be cloned.` (`src/js/BuiltinsObject.cpp`,
`structured_clone`'s function branch), and its `Function.prototype.toString`
formats as `function () {}` — spaced, and synthesised without the body — so
even quoting the engine's own description would not match Node. The Symbol
already matches (`Symbol()` both); it is the function description alone.

Found in Phase 670, which fixed the transfer-list wording and left this: the
suite `tests/suites/670-failed-structured-clone-keeps-its-sources-attached.cpp`
holds the function case to what was in scope (the refusal is a `DataCloneError`
carrying the clone's suffix, and the transfer sources stay attached).

A fix retains the function's source at parse time, or gives the clone refusal a
V8-shaped description of its own; changing `Function.prototype.toString`'s
format globally is not it — the engine's format passes test262's format test
and suites pin it. Measured against Node: `function(){}`, `function foo(){}`,
`class A{}`, and an arrow each differ; the message and the description are one
question, so both sinks answer alike.