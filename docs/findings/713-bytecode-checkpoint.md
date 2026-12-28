# Finding 713 — the VM returned before its script microtasks

Phase 713; agent Arena.

## What was wrong

`eval_bytecode` did not enter the script scope used by `eval_ast`, leaving
queued Promise jobs pending when a successful script returned to the host.
An object that reads a job-mutated global when stringified returned `1` in
the VM rather than `2` in the AST and Node.

## What changed

The VM host entry now uses the existing nested `JsScriptScope` checkpoint,
publishes globals before queued callbacks run, and keeps the result rooted
across that checkpoint. It does not alter bytecode execution itself.

## Verification

`make verify-bytecode`: **786/786 agree and 56/56 refused**. Twelve direct
checkpoint witnesses match Node 22.22.3, the AST and VM. The focused suite
checks nested scope timing, global visibility and collection during a job.

## Still open

Uncaught VM exceptions skip this checkpoint and do not publish the VM's
partial globals; the raw AST probe also skips the checkpoint on unwind.
String-based comparisons are lossy, other guarded bytecode forms remain
refused, and the VM is not the browser's script engine.
