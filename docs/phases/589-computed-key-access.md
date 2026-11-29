# Phase 589 — computed keys at each access

Task: the bytecode differential-oracle row's tree-walker computed reference
conversion defect; finding 589; agent Vega.

## What was wrong

Phase 588 found that the tree-walker cached the result of converting an object
key in a compound assignment or update. The base and key expressions should
run once, but the raw key is converted separately at the read and at the
write. A key whose conversion changes can select two different properties,
and a second conversion may have effects or throw. Logical assignment converts
only for accesses actually performed. The same applies to computed `super`.
Phase 586 had already fixed the ordering of simple stores; two of its tests
incorrectly assumed one conversion for compound/update operations.

## What changed

`Reference` keeps its raw `JsValue` key through its lifetime and converts it
on every `read_reference` and `write_reference`. Its counted `CellRef` handle
keeps the key alive during callbacks and collection; the reference also keeps
the base and super receiver alive. The existing nullish-base check and deferred
simple store ordering are unchanged. The two older assertions now expect two
conversions per compound/update operation.

## Verification

`tests/suites/589-computed-key-access.cpp` failed on its first witness before
the fix. Its 27 traces were checked against Node v22.22.3 (with `--expose-gc`
for GC traces): base/key evaluation once; changing conversions at getter,
RHS and numeric conversion; compound and updates; all logical assignments,
short circuits and throwing writes; `super` receiver and computed key;
nullish bases, Symbols and GC through getters, setters and conversions.
The six Phase 588 VM-only traces now pass on both engines and were added to
`make verify-bytecode`: **417/417 agree, 5/5 refused**. `make test` passed
622 suites and 114 cross-origin checks. `make conformance` passed 1973/1973;
`make js-conformance` passed 1153/1158 and 90/90 everyday; DOM 678/678, URL
1188/1188, XML 1718/1718, and WPT 9570/9824 with no unlisted failures.
`make diff-trees` and `PYTHONPATH=/tmp/589-pylibs make diff-xml` (lxml installed
there) passed, as did `make check-numbers`, `make check-suites` and
`python3 tools/ci/check_docs.py`. The three modes of `make deep`, run
separately with `python3 tools/fuzz/deep_pages.py --binary build/litebird
--quiet --random 300 --runs MODE --jobs 2`, passed: dumps 465/465, terminal
465/465 and html5lib 402/402. `make fuzz` passed. An ASan/UBSan build
(`make -j2 asan-build ASAN_BUILD_ALSO=build-asan/test_suite TEST_OPT='-O0 -g0'`)
passed the new suite and its 129 following suites in a single stretch.
`make asan-verify asan-js asan-dom asan-xml asan-wpt asan-xml-generated
asan-fuzz` also passed when run separately; the Expat-only XML differential
reported one known difference (that mode checks crashes and timeouts). Full
sanitizer unit coverage remains required in CI. `make asan-deep` passed
882 runs over 315 pages at depth 10,000 on a 2 MB stack.

## Still open

VM logical and destructuring assignments remain refused; BigInt and general
VM arithmetic coercion are separate work. Ordinary computed reads have their
own path and are not claimed fixed here. No external conformance improvement
is claimed.
