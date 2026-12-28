# Phase 588 — the VM keeps computed assignment references

Task: the bytecode differential-oracle row's computed assignment and update
reference defect; finding 588; agent Vega.

## What was wrong

For `base()[key()] = rhs()`, the VM ran the RHS first. A compound assignment
or update read through one evaluation of `base()` and `key()`, then evaluated
both again for the store. Side effects could therefore select a different
object or property, or run the RHS after a throwing reference expression.
Node resolves the expressions once and retains the raw key: an object key is
converted at the store for a simple assignment and at both read and store for
compound assignments and updates. Nullish bases are checked at the read for a
compound/update, but only at the store after the RHS for a simple assignment.

## What changed

The compiler keeps `[base, key]` on the VM stack, duplicates the pair for a
compound/update read, and uses `OpRotate3` or the new `OpRotate4` to arrange
values for `OpSetIndex`. The new `OpDup2` duplicates the pair without
re-evaluating either expression. Postfix preserves the numeric old value;
prefix and assignment return the stored value. `OpSetIndex` retains its base,
key and value as GC roots while key conversion or a setter executes, popping
the reference only after the store completes. Both new opcodes have names
for disassembly.

## Verification

`tests/suites/588-vm-computed-reference.cpp` failed on its first witness before
the change. Its 38 traces were checked against Node v22.22.3: simple and all
supported arithmetic compound forms, four update forms, effects and changing
base/key selections, nullish checks, throwing bases/keys/RHS/getters/setters,
accessor order, Symbol keys, numeric conversion, nested assignments, iterator
and finalizer cleanup, and GC during getters, conversion, RHS and setters.
Thirty-two witnesses that also match the tree-walker extend `make
verify-bytecode` to 411/411 agreements and 5/5 still refused after Phase 582.
The other six assert Node's answers against the VM alone: the tree-walker has
a distinct compound/update object-key conversion defect. `make test` passed
620 suites and 114 cross-origin checks, then 621 and 114 after merging Phase
587. Before that merge HTML conformance was 1973/1973, JS 1153/1158 and its
everyday probe 90/90, DOM 678/678, URL 1188/1188, XML 1718/1718, and WPT
9570/9824 with no unlisted failures. `diff-trees`, `diff-xml` and `make fuzz`
passed; after the merge the JS score and the oracle stayed the same, and
`check-numbers`, `check-suites` and `check_docs.py` passed.

Before merging Phase 587, `make asan TEST_OPT='-O0 -g0'` built the
instrumented engine and the new suite passed under ASan/UBSan. The full local
run was stopped in the unrelated deep-nesting suite at the sandbox's 3.8 GB
memory limit, so it is not a full sanitizer pass. Deep-page modes run
separately at two jobs passed on that tree: dumps 465/465, terminal 465/465
and html5lib 402/402. Full sanitizer and deep jobs remain required in CI.

## Still open

Phase 586 fixed simple-assignment key conversion in the tree-walker, but it
still converts object keys only once for compound/update references, unlike
Node. VM logical and
destructuring assignments remain refused; BigInt and general VM arithmetic
coercion are separate work. Ordinary computed reads have their own rooting
path and are not claimed fixed here. No external conformance improvement is
claimed.
