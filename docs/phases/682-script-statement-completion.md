# Phase 682 — statement completion (UpdateEmpty) in the tree-walker and the VM

Task: Row 66 (`The bytecode VM has a differential oracle since Phase 259`), the
script-completion half its own text names as the blocker for the refused script
witnesses — "script completion is not modelled" (`Phase 623`), "ambiguous script
completion" (`Phase 601`), and `while(true){try{1}finally{break}}`, "refused
until script completion is corrected" (`Phase 592`).
Finding 682; agent Plover.

## What was wrong

Both engines ran a script as a **sticky last-expression value**: a statement that
evaluated no expression left the slot alone, so the answer was the value of
whatever expression had run last, wherever in the program it was.

    $ ./build/litebird --run-js 'console.log(String(eval("1;switch(5){case 1:2}")))'
    1            # Node: undefined

ECMA-262 does not work that way. A StatementList completes with its **last**
statement (§13.2.2), each statement answers with its *own* completion, and every
construct that has no value of its own passes `undefined` to UpdateEmpty (§8.2):
`1; if (false) { }`, `1; while (false) { }` and `1; var x = 2` are all
`undefined`. A block and a label are the exception that proves the rule — they
complete like their last statement, so `1; { }` and `1; label: {}` are 1 — and
a `break` carries the empty completion out, which is why
`label: { 2; break label }` is 2 and `label: { 2; if (true) break label }` is
`undefined`.

The same defect had two independent forms: `JsEval.cpp`'s `exec()` wrote
`frame.completion` only for an `ExprStmt`, and `BytecodeCompiler.cpp` cleared
its completion slot only when *entering* a loop or a switch. Against Node, on a
matrix of 89 scripts, the tree-walker disagreed on 54 and the VM on 12.

## What changed

- **`JsInterpreter.hpp`**: `Frame::completion_empty`, a bit beside the value.
  "Empty" is not "the value `undefined`": `label: { if (true) { } }` is empty and
  a block may keep the value before it, `label: { if (true) break label }` is
  `undefined` and it may not.
- **`JsEval.cpp`, statement list**: `exec_list` settles each statement's
  completion the way §13.2.2 does — an empty completion takes what the list held
  before it, so `1; { }` stays 1 — and `settle_construct_completion` is where a
  construct with its own UpdateEmpty (`if`, `while`, `do`, `for`, `for…of`,
  `with`, `switch`, `try`) answers `undefined` when its own statements wrote
  nothing.
- **`JsEval.cpp`, `try`**: the block's completion is kept aside while the
  catch arm or the finalizer runs, so `1; try { 2 } finally { 3 }` is 2,
  `1; try { } finally { }` is `undefined`, and a catch that never ran cannot
  overwrite what the block wrote (`5; try { 1 } catch (e) { 2 }` is 1).
- **`JsEval.cpp`, `switch`**: a clause is evaluated as its own list, the clause's
  write — `undefined` included — is the case block's, and a switch that matched
  no clause answers `undefined` rather than the value before it.
- **`BytecodeCompiler.cpp`**: `emit_empty_completion()` replaces the old
  clear-on-entry; it is emitted where the tree-walker settles (the arm of an
  `if`, a loop's both exits, the no-clause path of a switch, each `try` arm),
  and the finalizer runs with the arm's completion saved in a hidden local and
  restored after (`try { 1 } finally { 2 }` is 1 in the VM now too).
- **`OpCode.hpp`, `VM.cpp`**: `OpSetLiteralSlot`, which writes a constant into a
  local without touching the VM's stack — the compiler's clear has to leave the
  stack exactly as the surrounding bytecode expects it.

## How it was verified

    $ python3 tools/conformance/verify_bytecode_agreement.py build/bytecode_probe
    agreement: 697 case(s) both paths must answer alike
      697/697 agree
      56/56 still refused, 0 no longer refused

Before this phase the same run failed 23 cases, five of them on the tree-walker
side. An 89-script matrix of statement completions (`eval('1;if(false){2}')` and
seventy-eight more like it, including every construct above and the `break` and
`continue` labels through `try`/`finally`) agrees with Node v22.22.3 line for
line: `build/probe/` holds the harness (`python3 build/probe/drive.py`). The
unit suites pass, `tests/suites/682-script-statement-completion.cpp` holds the
answers, and two suites that had the old sticky values written into them were
corrected to the standard's: `456-the-vm-catches-exceptions.cpp`
(`try{1;throw 2}catch(e){}` is `undefined`, `5;try{}catch(e){}` is `undefined`)
and `464-the-vm-runs-finally.cpp` (`try{1;}finally{2;}` is 1,
`try{throw 2}catch(e){e}finally{let e=4;e}` is 2).

## What is still open

- The bytecode compiler still answers `undefined` where a `try`'s block wrote a
  value *and* its finalizer ran through the inlined (return-path) copy: the
  normal path restores the saved completion, the inlined one keeps `undefined`.
  It is a VM bytecode shape, not a completion-model gap, and is left for the
  oracle's next `AGREES` entry.
- A `for` loop whose initializer is a `let` is not compiled, and labelled
  statements remain refused (`Statement is not supported by the bytecode
  compiler`), so a script that uses either is still the tree-walker's alone.
- `(1e21).toString(7)` remains inexact (finding 682 does not touch it), and the
  strict-mode legacy-octal check (`'use strict'; 010`) is still absent from the
  lexer.
