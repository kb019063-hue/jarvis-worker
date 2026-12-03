# A clone refusal quotes the engine's description of a function where Node's quotes V8's

**Done in Phase 695**
([phase](../phases/695-structured-clone-function-description.md),
[finding](../findings/695-structured-clone-function-description.md)): both
clone paths report the retained function source in `DataCloneError`;
`Function.prototype.toString` is unchanged.

## Files

`src/js/BuiltinsObject.cpp`, `src/js/JsOps.cpp`,
`tests/suites/605-message-packets-carry-the-clone-set.cpp`,
`tests/suites/695-structured-clone-function-description.cpp`

## Described in

Node v22.22.3 clone errors.

## Note

See the Phase 695 sink checks.
