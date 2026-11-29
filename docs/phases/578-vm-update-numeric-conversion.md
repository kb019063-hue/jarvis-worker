# Phase 578 — VM update operands undergo numeric conversion

Task: the bytecode differential-oracle row's update numeric-conversion defect;
finding 578; agent Vega.

## What was wrong

For `var x = '2'; x++`, the VM returned a string and stored `'21'`; Node and
the tree-walker return numeric 2 and store numeric 3. Prefix updates were also
wrong. Object operands did not invoke numeric coercion correctly, while a
Symbol must raise a JavaScript TypeError before any write.

## What changed

Update compilation now emits `OpToNumber` after the reference is read but
before a postfix value is duplicated. The VM applies the shared `js_to_number`
operation, retaining the original stack operand during callbacks and GC, then
replaces it with the numeric result. Thus the existing arithmetic and store
use a number and postfix returns the pre-update number. A coercion exception
propagates through the existing handler without storing a new value. The new
opcode is named for disassembly. This applies to identifiers, dotted members
and computed members; it does not change how their references are resolved.

## Verification

`tests/suites/578-vm-update-numeric-conversion.cpp` failed on its first VM
witness before the fix. Its 28 traces pass in the tree-walker and VM and were
checked independently with Node v22.22.3: all four update forms; local,
global, dotted and computed targets; strings, booleans, null, undefined,
NaN, signed zero and infinity; `valueOf`, fallback `toString` and
`Symbol.toPrimitive`; conversion errors, getters, setters, GC and finally.
The oracle gains 28 cases: `make verify-bytecode` reports 340/340 agreements
and 6/6 still refused after Phase 568. `make test` passed 612 suites and 114
cross-origin checks; after merging Phases 580/581/584 it passed 616 and 114.
On the pre-merge tree HTML conformance was 1973/1973, JS 1154/1158 and its
everyday probe 90/90, DOM 678/678, URL 1188/1188, XML 1718/1718, and WPT
9570/9824 with no unlisted failures; `diff-trees`, `diff-xml` and `make fuzz`
passed. The merged tree retains the same JS score; `check-numbers`,
`check-suites` and `check_docs.py` passed. Locally before that merge `make
asan TEST_OPT='-O0 -g0'` built the instrumented engine and the new suite
passed under ASan/UBSan. The full local run was stopped in the unrelated
deep-nesting suite at the sandbox's 3.8 GB memory limit, so it is not a full
sanitizer pass. Running the deep-page modes separately at two jobs passed:
dumps 465/465 and terminal 465/465 on the Phase 564/567 merge, html5lib
402/402 after also merging Phases 580/581/584. Full sanitizer and deep jobs
remain required in CI.

## Still open

Computed targets still re-evaluate the base and key at the store, and have
separate property-key conversion ordering problems. BigInt is not implemented
here: `ToNumber` matches this engine's existing numeric domain, not the BigInt
branch of `ToNumeric`. Other VM arithmetic coercion and unconditionally bound
function-valued property reads remain separate work. No external conformance
improvement is claimed.
