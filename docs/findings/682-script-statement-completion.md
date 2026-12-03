# Finding 682 — a script answered with the last expression, not its last statement

Phase 682; agent Plover.

## What was wrong

Both engines completed a script with the value of the last **expression** that
had run anywhere in it, and a statement that evaluated no expression left that
value standing:

    $ ./build/litebird --run-js 'console.log(String(eval("1;if(false){2}")))'
    1                     # Node: undefined
    $ ./build/litebird --run-js 'console.log(String(eval("1;try{}finally{}")))'
    1                     # Node: undefined
    $ ./build/litebird --run-js 'console.log(String(eval("1;try{2}finally{3}")))'
    3                     # Node: 2

ECMA-262 §13.2.2 completes a StatementList with its last statement, every
construct with no value of its own passes `undefined` to UpdateEmpty (§8.2), and
§14.15.3 gives each arm of a `try` an UpdateEmpty of its own — the finalizer's
value is thrown away when it completes normally. A block, a label and an
`;` are the shapes that carry a value forward: `1; { }` and `1; ;` are 1.

The result was an answer that depended on where in a program an expression sat
rather than on what its last statement was, so two scripts that end the same way
answered differently, and a script's value changed when an unrelated statement
was added after the expression.

## What changed

`Frame::completion_empty` beside `Frame::completion` tells "empty" apart from the
value `undefined`, which the language does not confuse: a block with an empty
last statement keeps the value before it (`1; { }` is 1), and a `break` out of a
statement that answered `undefined` does not (`label: { 2; if (true) break
label }` is `undefined`). `exec_list` applies §13.2.2 statement by statement,
`settle_construct_completion` is the UpdateEmpty each of `if`, the loops, `with`,
`switch` and `try` passes at its own end, and the bytecode compiler emits the
same settles with `emit_empty_completion()` at the same places — including a
saved completion slot, restored after a finalizer, so the VM's `try { 1 }
finally { 2 }` is 1 too. `OpSetLiteralSlot` writes the constant into a local
without disturbing the VM's stack.

## How it was verified

    $ python3 tools/conformance/verify_bytecode_agreement.py build/bytecode_probe
    agreement: 673 case(s) both paths must answer alike
      673/673 agree
      48/48 still refused, 0 no longer refused

and 89 statement-completion scripts in `build/probe/cases.txt` answered by both
the engine and Node v22.22.3 (`python3 build/probe/drive.py`) agree on every
line. `tests/suites/682-script-statement-completion.cpp` holds them.

## What is still open

- The VM still answers `undefined` where a `try`'s block wrote a value and its
  finalizer ran through the inlined return path; only the normal path restores
  the saved completion.
- `while(true){try{1}finally{break}}` is still refused by the compiler, but now
  for the jump it makes — "A jump from try, catch or finally is not supported"
  — not for the script completion that Phase 592 named as the reason. The
  tree-walker answers `undefined` there, as Node does.
- Labelled statements and `for`-loops with a `let` initializer remain
  uncompilable, so a script that uses them is the tree-walker's alone.
