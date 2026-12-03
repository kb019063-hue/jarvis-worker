# Finding 695 — clone refusals discarded function source descriptions

Status: **resolved in Phase 695**
([`docs/phases/695-structured-clone-function-description.md`](../phases/695-structured-clone-function-description.md)).

## The finding

Node v22.22.3 includes a function's source description in the
`DataCloneError` raised by `structuredClone(function () {})` and
message-posting APIs. The engine replaced it with the generic kind name:
`a function could not be cloned.` on the direct path and
`A function could not be cloned.` through the packet writer.

## Why it happened

`structured_clone` in `BuiltinsObject.cpp` passed the literal `a function` to
its error helper. `StructuredCloneWriter::unsupported` in `JsOps.cpp` built a
message from `unsupported_clone_kind`, which returned only `function`. Both
paths had access to the function value, whose parsed node already retains
source text, but neither used its description.

## Resolution

Both paths now use `JsValue::to_string()` when the unsupported value is a
function. That method returns retained source text for script functions and
classes, without changing the JavaScript `Function.prototype.toString`
method. The common packet writer carries the same description through
MessagePort and Window `postMessage`; other refusal wording is unchanged.

## Verification

`tests/suites/695-structured-clone-function-description.cpp` checks exact
Node v22.22.3 messages for anonymous and named functions, a class, an arrow,
an async function, a dynamically constructed function, and a native function
through three sinks. The updated Phase 605 packet suite pins the new
source-derived message.
