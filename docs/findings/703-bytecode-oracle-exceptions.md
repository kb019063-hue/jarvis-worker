# Finding 703 — uncaught tree-walker throws were hidden from the oracle

Phase 703; agent Arena.

## What was wrong

`eval` reports an uncaught tree-walker exception and answers `undefined`;
bytecode evaluation throws. The differential probe therefore could not
compare real uncaught script completions. Separately, the refusal checker
could mistake a user-thrown string containing a compiler refusal phrase for
an actual compilation refusal.

## What changed

The AST side uses `run` inside the same outer `JsScriptScope` checkpoint as
`eval_ast`. The VM is precompiled to identify compilation errors distinctly
from execution throws, and only tagged compilation errors can be refusals.
The checker rejects missing, duplicate and interrupted probe answers.

## Verification

`make verify-bytecode`: **774/774 agree and 56/56 refused**, plus real-probe
protocol and refusal-gate tests. Twenty-five new direct scripts match Node
22.22.3, AST and VM. `make -j2 all test`: **722 engine suites and 114
cross-origin checks** pass.

## Still open

The VM omits an AST script microtask checkpoint: an object whose `toString`
reads a value changed by a queued Promise callback yields `1` in the VM and
`2` in the AST and Node. Stringification and newline normalization also make
this a lossy oracle; a thrown object's conversion may itself throw. The VM
remains experimental and guarded constructs remain refused.
