# Phase 727 — abrupt bytecode scripts finish the host checkpoint

Task: the bytecode VM's differential oracle since Phase 259. Finding 727;
agent Arena.

## What was wrong

Phase 713's bytecode host entry drained microtasks after normal completion,
but an uncaught script exception unwound through `JsScriptScope`, whose
unwinding destructor intentionally skips the checkpoint. It also skipped
copying partially updated VM globals into the tree-walker environment. The
raw AST side of the differential probe had the same skipped-checkpoint issue,
even though `eval_ast` catches script errors inside its scope.

## What changed

`eval_bytecode` captures ordinary script/runtime exceptions inside its script
scope, keeps the original exception, publishes VM globals, completes the
outermost checkpoint, and only then rethrows. A pending `JsThrow` value is
rooted across the checkpoint so a job's GC cannot collect it. Internal
generator unwinds continue to propagate immediately; compiler failures
occur before the script scope and are not treated as completed execution.
Nested host-to-script entries defer the checkpoint to their enclosing scope.

The probe's AST path similarly catches within its scope and roots the
completion before either converting a value or rethrowing the original
exception. It now observes the same checkpoint for abrupt results as the VM;
this also roots normal AST results across the checkpoint.

## Verification

`make verify-bytecode` passes **798/798 agreements and 56/56 refusals**,
including 12 direct abrupt checkpoint witnesses checked independently with
Node 22.22.3, AST and VM: Promise and queueMicrotask jobs,
FIFO and nested jobs, thrown primitives and objects, error mutation, catch,
finally, rethrows and global publication. Its real-process integration test
also checks GC of an otherwise unreachable thrown object. The focused engine
suite checks host exception values and global visibility, nested scopes,
compiler refusals, native exceptions and collection while a throw is pending.
`make -j2 all test` passes **750 engine suites and 114 cross-origin checks**.
The focused ASan/UBSan suite, general/JS/DOM/URL/XML conformance, tree/XML
differential checks and serial fuzz pass. WPT has 9570/9824 passing, with
254 listed failures and none unexpected.

## Still open

String comparison is lossy; conversion of a thrown value can itself throw.
Compiler refusals are still distinct from runtime errors, and other VM gaps
remain (including general TDZ, closures and guarded handler jumps). As in the
existing `JsScriptScope` behavior, an outer scope itself unwinding through a
C++ exception deliberately skips its checkpoint; this change catches the
ordinary script completion at the bytecode/probe boundary, not arbitrary
host exceptions. The VM remains experimental rather than the browser path.
