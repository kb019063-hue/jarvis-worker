# Phase 713 — bytecode host calls finish the script checkpoint

Task: the bytecode VM's differential oracle since Phase 259. Finding 713;
agent Arena.

## What was wrong

A successful `eval_bytecode` returned to its host without the outer
`JsScriptScope` used by the AST path. A Promise or `queueMicrotask` job could
remain pending while the host observed the result. Phase 703's witness
returned an object whose `toString` reads a global changed by a Promise job:
Node and the AST gave `2`, but the VM gave `1`.

## What changed

A successfully compiled bytecode script executes inside `JsScriptScope`.
On normal completion its globals are copied to the tree-walker's environment
before the outermost checkpoint runs queued jobs. A temporary GC root holds
the completion through the checkpoint, since a job can collect while the
host's result is otherwise unreachable. The scope nesting rules are shared
with other script entry points: an enclosing host-to-script scope defers the
checkpoint until its own exit.

## Verification

`make verify-bytecode` has **786/786 agreements and 56/56 refusals**, including
12 new direct scripts independently checked with Node 22.22.3, AST and VM.
They cover Promise and `queueMicrotask` jobs, FIFO and nested order, chains,
rejection handlers, globals, object properties and a primitive snapshot. The
real-probe integration test now requires the original witness to return `2`
on both paths. `tests/suites/713-bytecode-checkpoint.cpp` checks subsequent
host reads, nesting and a GC during the checkpoint. `make -j2 all test`
passes **731 engine suites and 114 cross-origin checks**; the focused
ASan/UBSan suite, general/JS/DOM/URL/XML conformance, tree/XML differential
checks and serial fuzz pass. WPT has 9570/9824 passing, with 254 listed
failures and none unexpected.

## Still open

This change covers **normal completions**. An uncaught exception unwinds
`JsScriptScope`, whose destructor deliberately skips the checkpoint during
C++ unwinding; bytecode global synchronization on that path also remains
unchanged. The raw AST oracle has the same unwinding limitation, unlike the
host `eval_ast` which catches within its scope. Results and throws are still
compared as lossy strings; other bytecode compiler refusals and VM limitations
remain, including general TDZ, closures and handler jump completions. The VM
is experimental and is not used to execute browser pages.
