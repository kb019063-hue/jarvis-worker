# A clone refusal describes a symbol and a WeakMap as Node does

**Done in Phase 862.** Both refusals quote the value now: a symbol by its
own description and a `WeakMap`/`WeakSet`/`Promise` in the inspection form
Node prints. The `structuredClone` path, which had its own sentence, is fixed
with them. See [the phase](../phases/862-the-refusal-names-the-value.md). The `DataCloneError` that `postMessage` raises for a value it cannot
clone names a symbol and a WeakMap in the engine's words, and Node's words name
the value itself:

- `postMessage(Symbol('s'))`: engine `A symbol could not be cloned.`; Node
  `Symbol(s) could not be cloned.`
- `postMessage(new WeakMap())`: engine `A WeakMap could not be cloned.`; Node
  `#<WeakMap> could not be cloned.`

Named in Phase 691, section 5 ("the descriptions inside the sentences"). The
function case was done in Phase 695 (`function(){} could not be cloned.`).

## Files

`src/js/BuiltinsObject.cpp` and `src/js/JsOps.cpp` (the description used by the
clone writer's refusal), with the Phase 695 suite as the model for the check.

## Described in

Node v22.22.3 (measured, `MessageChannel` port), Phase 691 section 5, Phase 695
(`docs/tasks/670-a-clone-refusal-quotes-the-engine-s-description-of-a-function.md`)

## Note

Found in Phase 813. Node measures these with the same `DataCloneError` class;
only the text differs.
