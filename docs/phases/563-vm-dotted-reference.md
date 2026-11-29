# Phase 563 — the VM retains dotted assignment references

Task: the bytecode differential-oracle row's repeated dotted base evaluation;
finding 563; agent Vega.

## What was wrong

For `base().x += 3` and `base().x++`, the compiler evaluated `base()`
for the read and again for the store. If it selected a different object the
VM wrote the result there, unlike Node and the tree-walker, which resolve the
reference once. Getters, setters, throws, a changed variable and garbage
collection can expose the same defect.

## What changed

For compound dotted assignment the compiler keeps the original base on the
VM stack, duplicates it for the read, evaluates the RHS and stores through the
original. Nullish reads and getter exceptions still precede the RHS. Simple
assignment retains Phase 552's base-before-RHS, nullish-check-at-store order.
Dotted prefix/postfix updates likewise retain the base; a new `OpRotate3`
rearranges `[base, old, new]` into `[old, new, base]` so the existing store
can run and postfix returns the old value. Prefix uses `OpSwap` and returns
the new value. The base stays rooted on the VM stack across callbacks.

## Verification

`tests/suites/563-vm-dotted-reference.cpp` failed on its first witness before
the change and passes afterwards. The 22 traces were independently checked
with Node v22.22.3 and run through both the tree-walker and the VM: all five
supported compound operators, four update forms, changing bases and RHS,
accessors and their order, base/getter/RHS/setter throws, nullish reads,
nesting, finalizer flow and garbage collection during callbacks. The
bytecode oracle gains those 22 witnesses: `make verify-bytecode` gives
275/275 agreements and 8/8 still refused. `make test` passed 595 suites and
114 cross-origin checks; after merging main through Phase 566 it passed 605
and 114. HTML conformance is 1973/1973, JS 1154/1158 and
its everyday probe 90/90, DOM 678/678, URL 1188/1188, XML 1718/1718, and
WPT 9570/9824 with no unlisted failures. `diff-trees`, `diff-xml`,
`check-numbers`, `check-suites` and `check_docs.py` pass, as does `make
fuzz`. Locally `make asan TEST_OPT='-O0 -g0'` built the instrumented engine
and suite, and the new suite passed under ASan/UBSan; the full run was stopped
during the unrelated deep-nesting suite as it approached the sandbox's 3.8 GB
memory limit, so it is not a full local pass. A three-minute aggregate `make
deep` attempt timed out; running its three modes separately at two jobs on
the Phase 561 tree passed: dumps 465/465, terminal 465/465, html5lib 402/402.
Full sanitizer and deep jobs remain required in CI.

## Still open

Computed assignment and update targets still re-evaluate base and key. VM
update arithmetic still does not apply the correct numeric conversion for all
operand types (for example a string or an object); the witnesses here use
numbers and do not claim a general update fix. Function-valued property
reads are still unconditionally bound, and non-nullish computed-key conversion
order is separate work. No external conformance improvement is claimed.
