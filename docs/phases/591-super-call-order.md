# Phase 591 — super call argument order

Task: `super(...)` argument evaluation before the constructor check; finding
591; agent Vega.

## What was wrong

The tree-walker rejected a non-constructor superclass before evaluating the
argument list. ECMA-262 §13.3.7.1 selects the superclass first, evaluates all
arguments (including spreads), and only then checks `IsConstructor`. Effects
were lost, and an exception from an argument could be replaced by `TypeError`.

## What changed

`eval_super_call` keeps the selected `JsValue` parent alive during argument
evaluation and checks constructibility afterward. It still selects the parent
before evaluating arguments, even if those arguments change the active class's
prototype. Nothing about other constructor checks or calling built-ins changed.

## Verification

`tests/suites/591-super-call-order.cpp` failed before the change. Afterward
`make -j2 test` passed 623 engine suites and 114 cross-origin checks. It tests
argument effects, argument and spread exceptions, spread iteration, parent
prototype mutations in both directions, and collection during argument
evaluation. The ordinary invalid-parent and abrupt-argument traces agree with
Node v22.22.3. That Node version instead observes the changed superclass in the
mutation cases and skips the iterator for the invalid-parent spread case; the
suite follows ECMA-262's explicit ordering rather than those Node outcomes.

`python3 tools/conformance/run_test262.py language/expressions/super --jobs 2`
reports 92/94 passed: `realm.js` needs `$262`, and the original
`call-proto-not-ctor.js` still fails because `parseInt` is incorrectly treated
as constructible. This separate pre-existing issue is tracked in AGENTS.md;
there is no claim that the test262 case is fixed. `make conformance` passed
1973/1973; JS 1153/1158 and everyday 90/90; DOM 678/678; URL 1188/1188;
XML 1718/1718; WPT 9570/9824 with no unlisted failures. `make diff-trees` and
`PYTHONPATH=/tmp/591-pylibs make diff-xml` (with lxml installed there) passed.
Deep pages at depth 200,000, run separately with `python3
tools/fuzz/deep_pages.py --binary build/litebird --quiet --random 300 --runs
MODE --jobs 2`, passed dumps 465/465, terminal 465/465 and html5lib 402/402.
`make -j2 fuzz` passed. `make -j2 asan-build
ASAN_BUILD_ALSO=build-asan/test_suite TEST_OPT='-O0 -g0'` built; an ASan/UBSan
stretch containing the new suite passed 130/130. Full sanitizer unit tests
remain for CI because the sandbox has 3.8 GB of memory. Separate
`asan-verify`, `asan-js`, `asan-dom`, `asan-xml`, `asan-wpt`,
`asan-xml-generated`, and `asan-fuzz` targets passed; the Expat-only XML
differential reported one known difference. `make asan-deep` passed 882 runs
on 315 pages at depth 10,000.

## Still open

Native non-constructor functions are generally marked constructible and need
an independent audit. Proxy and cross-realm `$262` conformance are separate.
