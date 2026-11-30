# Phase 610: JSON reviver arrays use a captured-length index walk

## Defect and fix

`internalize` used enumerable own keys for both arrays and other objects.
The standard's array branch is different: capture LengthOfArrayLike once,
then Get and visit each index from zero up to that length. A hole is still
a visit (possibly reading an inherited value), a non-enumerable index is
still an index, and a named extra property is not an array element.

The difference is observable when an earlier reviver callback changes a
later array before its traversal starts, or fills a hole while traversal is
in progress. Enumeration skipped these required visits and could invoke
unrelated named getters instead. Deleting a future *original* element
*during* traversal already happened to work because the old key snapshot
contained it; deleting it *before* traversal did not.

A shared child-visit lambda retains the existing recursion/source matching,
delete and write-back operations. Genuine arrays now capture `length` once
and stream numeric index keys through that lambda. Their length is already
a valid integral uint32, so ToLength does not alter it. Arguments have array
backing storage here but are not arrays under IsArray; they remain on the
object enumeration branch. Named object properties, cross-origin key
handling and write-back descriptor behavior are not changed.

Streaming matters: an array can have length 4,294,967,295 and throw from
its first callback. The traversal must not allocate billions of key strings
before allowing that callback to run.

See [finding 610](../findings/610-json-reviver-arrays-used-own-keys.md).

## References and independent oracle

- ECMA-262 at [`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html), `sec-internalizejsonproperty`: the IsArray branch captures LengthOfArrayLike and increments the index until that captured bound. The non-array branch uses EnumerableOwnProperties.
- test262 pinned to `2e58f87d8350ad51224617a041c6e041d52f8444`.
- Node **v22.22.3 --expose-gc** passes **29/29** focused checks.

## Focused verification

`tests/suites/610-json-reviver-array-indices.cpp` collects failures and
asserts the final result, so an unexpected script exception cannot silently
pass the C++ harness. Its 22 matrix cases cover holes before traversal,
pre-walk growth/shrinkage, hidden data/accessor indices, ignored named and
non-index keys, sparse/dense replacements, inherited hole values, live
mutations during traversal and source presence/absence. Seven additional
checks cover creating/throwing at a missing index, never reading an ignored
named getter, array-like and arguments controls, root-array length capture,
and the maximum-length first-callback throw without materialized keys.
Each matrix case requests collection once when supported.

The saved base `b6d0287a5ffe0044390e63f6a10b949bf87323a6` fails **16/29**
checks. The fixed plain engine passes **29/29**. Main's Phase 598 terminal
flag work (`661da69e`) was merged before the fix/build; it does not change
JSON traversal.

All JSON test262 cases: **140/166 before and after, zero changed statuses**.
The pinned tests have no pre-walk hole/hidden-index/extra-name cases without
Proxy. Its remaining failures need Proxy (19), BigInt literals (six), or
the realm harness (one). No test expectation or floor is adjusted.

### Reproduce

Save a base binary as `build/litebird-before-610` before applying the fix.

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/610-json-reviver-array-indices.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/610-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
node --expose-gc build/610-probe.js
build/litebird --run-js "$(cat build/610-probe.js)"
python3 tools/conformance/run_test262.py built-ins/JSON \
  --binary before=build/litebird-before-610 --binary now=build/litebird \
  --json build/610-test262-comparison.json
```

## Broader verification

Results are recorded here once complete. No expected answers, shared suite
counts, floors or metrics are changed. Full `make asan` and `make deep`
belong to CI, not this 4 GB sandbox, as AGENTS.md requires. Only the own
focused script is run alone under the canonical sanitizer engine locally.
