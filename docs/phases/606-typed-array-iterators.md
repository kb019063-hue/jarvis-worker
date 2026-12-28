# Phase 606 — typed arrays share the Array Iterator prototype

Task: the typed-array iterator portion of "What an iterator still is not";
finding 606; agent Vega.

## What was wrong

Typed-array iterators were plain objects with private per-instance `next` and
`@@iterator` functions. They did not inherit `%ArrayIteratorPrototype%`, did
not expose the standard tag or inherited iterator helpers, did not share the
ordinary array iterator's `next`, and ignored a replaced prototype `next`.
Their closure retained the buffer state without tracing the view. The typed
array `values` and `Symbol.iterator` methods were different functions.
Array methods borrowed for typed arrays read a potentially shadowed `length`
and missed detached/out-of-bounds checks on each step.

## What changed

Typed-array keys, values and entries use `js_make_iterator` and the array
iterator prototype. Their step keeps the view as a collector-visible root,
rechecks bounds and length on every step and reads current elements. `values`
and `Symbol.iterator` are the same non-constructible method. The shared array
`next` rejects other iterator kinds, permits array and typed-array iterators,
and drops roots on exhaustion. Array iterator methods borrowed on a typed
array use the view's internal length and bounds rather than its `length`
property. Abrupt steps do not finish the iterator.

## Verification

`tests/suites/606-typed-array-iterators.cpp` failed before the change; the new
suite passes with `LITEBIRD_SUITE_SHARD=1/3
LITEBIRD_SUITE_CUTS=typed_array_iterators_share_array_iterator_prototype,color_parsing
./build/test_suite`. It covers the shared prototype and tag, both borrowed
`next` directions, invalid receivers, aliases, replaced `next`, live mutation,
collection, resize/detach and borrowed Array methods. Node v22.22.3 agrees with
the checks except that its resizable view iterator resumes after it reported
done; ECMA-262 §23.1.5.2.1 clears the iterated array on exhaustion.

`make -j2 test` passed 633 suites and 114 cross-origin checks. After pushing,
`make -j2 asan-build ASAN_BUILD_ALSO=build-asan/test_suite TEST_OPT='-O0 -g0'`
and the isolated suite with `ASAN_OPTIONS=detect_leaks=0` passed. `make -j2
fuzz` passed; `make verify-collection-iterators` passed 33/34 and `make
gc-oracle` passed. Deep and full sanitizer checks are CI's.
`make conformance` 1973/1973, JS 1153/1158 plus 90/90 everyday, DOM 678/678,
URL 1188/1188, XML 1718/1718, and WPT 9570/9824 with zero unlisted failures;
`make diff-trees` and `PYTHONPATH=/tmp/606-pylibs make diff-xml` passed. The
pinned test262 `ArrayIteratorPrototype` and typed-array `keys`, `values`,
`entries` directories report 61/86 with
`python3 tools/conformance/run_test262.py built-ins/ArrayIteratorPrototype
built-ins/TypedArray/prototype/values built-ins/TypedArray/prototype/keys
built-ins/TypedArray/prototype/entries --jobs 2`; remaining cases need BigInt
or the `$262` harness. There is no before/after score claim.

## Still open

The other iterator kinds' shared `next` still accept an iterator of a different
kind; this phase narrows the array iterator's own brand check only. General
symbol-key representation and RegExp String Iterator `return` remain separate
work. BigInt typed arrays and `$262` are not implemented here.
