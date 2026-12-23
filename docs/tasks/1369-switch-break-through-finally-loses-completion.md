# A `switch` `break` through a nested `try`/`finally` loses its completion in the tree-walker

During differential testing for Phase 1369 against Node v22.22.3, three `switch` statements whose `break` unwound a nested `try`/`finally` inside an outer `finally` returned `undefined` from the tree-walker (`JsEval.cpp::exec_switch`), while both Node v22.22.3 and the bytecode VM returned the expected expression completion:

- `switch(1){case 1:try{10;break}finally{try{20}finally{30}}}` — Node and VM return `10`; AST returns `undefined`.
- `switch(1){case 1:try{10;break}finally{try{20;break}finally{30}}}` — Node and VM return `20`; AST returns `undefined`.
- `switch(1){case 1:try{10;throw 2}finally{try{20;break}finally{30}}}` — Node and VM return `20`; AST returns `undefined`.

Single-level `switch(1){case 1:7;try{2;break}finally{3}}` returns `2` on all three.

**Still open:** inspect `exec_switch` and `exec_try`'s `frame.completion_empty` / `ArmCompletion` interaction in `src/js/JsEval.cpp` when a `break` exits a `switch` through nested `try`/`finally` blocks, fix it, and add the three cases above to `tools/conformance/verify_bytecode_agreement.py`.

## Files

`src/js/JsEval.cpp`, `tools/conformance/verify_bytecode_agreement.py`

## Described in

`docs/phases/1369-script-try-jump-completion.md`, `docs/findings/1369-script-try-jump-completion.md`

## Note

Not touched in Phase 1369 because PR #1323 claims `src/js/JsEval.cpp`.
