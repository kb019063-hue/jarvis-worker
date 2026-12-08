# The bytecode VM throws `ReferenceError` where a function reads a `let` of the block it stands in

Measured on 8 December 2026 by the landing session, with
`tools/conformance/verify_bytecode_agreement.py`'s own `run_probe` on
`build/bytecode_probe`, Node 22's `vm.runInNewContext` as the second
implementation, on `main` at `d0c8f7a` and on `main` with Phase 936 (which
gives the VM the temporal dead zone of a block, a function body, a `for`
head and a `catch`: of 94 programs about it the VM answered 57 as Node does
before it and 67 with it, refused 25 and 21, and lost none).

Six programs are answered by the VM, not refused, and answered otherwise
than Node and than this engine's own interpreter, before Phase 936 and with
it:

| the program | Node and the interpreter | the VM |
| :--- | :--- | :--- |
| `{ function f() { return x; } let x = 1; f() }` | `1` | throws `ReferenceError` |
| `{ var f = function () { return x; }; let x = 2; f() }` | `2` | throws `ReferenceError` |
| `{ let f = () => x; let x = 3; f() }` | `3` | throws `ReferenceError` |
| `{ let x = 1; var f = () => { x++; return x; }; f(); f() }` | `3` | throws `ReferenceError` |
| `function f() { let x = 1; function g() { return x; } x = 7; return g(); } f()` | `7` | throws `ReferenceError` |
| `{ function g() { return 1; } } typeof g` | Node `function`; the interpreter `undefined` | `undefined` |

The first five are one thing: a function that reads, when it is called, a
`let` of the block or the function it was made in. The row of the VM says
it has no closures and refuses what it cannot do; these it does not refuse.
`make verify-bytecode` passes (0 failures), so its corpus has none of them.
The sixth is the interpreter's as well: a function declared in a block is
not seen after the block in sloppy code, where Node sees it.

The VM is not what runs a page; the interpreter is, and it answers all of
the first five as Node does.

**Still open:** the five (to refuse or to answer), a case of each in the
oracle's corpus, and the sixth in both.
