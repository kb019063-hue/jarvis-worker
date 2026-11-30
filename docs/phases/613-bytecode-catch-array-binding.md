# Phase 613 — an array binding in a bytecode catch

Task: the Phase 259 bytecode oracle's catch-pattern refusal. Finding 613;
agent Arena.

## What was wrong

`try { throw [1]; } catch ([e]) { e; }` was refused by the bytecode compiler,
which only accepted an identifier as a catch parameter. Array bindings need
iterator semantics, catch-local slots and correct cleanup when acquiring or
closing the iterator throws.

## What changed

A catch array pattern without defaults now uses the existing array-binding
compiler. It consumes the thrown value, creates lexical locals for its bound
names, pulls and closes its iterators, and leaves those locals to the catch
scope's existing cleanup. Holes, rest and nested arrays work within that
slice. The existing runtime handler and cursor machinery takes binding errors
to an outer catch or finalizer and preserves abrupt-completion precedence.

Defaults are refused at any depth because a default can observe a catch
binding before initialization and the VM does not model lexical TDZ. Object
patterns remain refused. Functions within catch, jumps out of catch, and the
existing control-flow restrictions remain refused too. The compiler's general
closure support remains incomplete: for example, an iterator callback that
captures an outer local is already unsupported semantically and is not fixed
by this work.

## Verification

- `make verify-bytecode`: **493/493 agree and 12/12 refused**. The original
  refusal and 27 witnesses were added; three refusal witnesses retain default
  and object-pattern guards.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: six
  readings pass. All 28 new agreement scripts were also checked against Node
  22 (with `gc` stubbed there).
- `make -j2 all test`: **638 engine suites and 114 cross-origin checks pass**
  before the last five iterator/GC witnesses; the updated focused suite then
  passed separately. `tests/suites/613-bytecode-catch-array-binding.cpp`
  checks lexical shadowing, nested binding, return/finally, GC and iterator
  close/error precedence.
- An exploratory 441-case matrix of patterns, source shapes, catch-body
  completions and outer handlers agreed across Node, the tree-walker and VM.

## Still open

Defaults, object catch patterns, closures and jumps from catch are refused;
other existing bytecode restrictions and the VM's general closure and TDZ
limitations remain. The experimental VM does not execute browser pages.
