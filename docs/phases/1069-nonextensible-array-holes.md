# Phase 1069 — non-extensible array holes are not properties

A dense hole is an absent property, but the array index write path checked
extensibility only past the element vector. Sealed and non-extensible arrays
could acquire an index in a hole; `fill`, `sort` and other methods continued
instead of throwing at that write. Frozen arrays also refused an own or
inherited index setter before giving it a chance to run.

The index setter now lets mapped own accessors and applicable inherited
setters handle writes first. Existing frozen data properties remain
non-writable; otherwise a new index, whether a dense hole or beyond the
vector, needs an extensible receiver. Ordinary own writes and property
descriptors are unchanged. No array method is special-cased.

## Verification

* `make -j2 suite SUITE=tests/suites/1069-nonextensible-array-holes.cpp`
  passes, covering direct sloppy and strict writes, `Reflect.set`, existing
  dense and sparse properties, mapped data, holes, methods, and own and
  inherited setters on non-extensible, sealed and frozen arrays.
* With baseline main at `/tmp/1069-watch/pm/litebird`, run
  `WATCH_STATE=/tmp/1069-watch WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/array/1069-closed-array-writes`.
  Chromium 158 and Node 22.22.3 agree on 352 lines: differences fall from 66
  to 0, 66 mended and none lost. The independent neighbour matrix
  `tests/array/1069-array-neighbours` has 3,276 lines, 615 to 169 differences,
  446 mended and none lost; Node agrees with Chromium on every line. The
  `1069-array-receivers` matrix checks 896 combinations of keys, descriptors,
  closed states and `Reflect.set` receivers: 11 to 0 differences, all
  mended, none lost; Node again agrees with Chromium on every line.

## Still open

Sealed length shrinking over absent tail indices is incorrectly refused (new
[task](../tasks/1069-a-sealed-array-cannot-shrink-across-a-hole.md)). Other
array method/length and frozen sort discrepancies in the neighbour matrix
are unchanged; `splice`'s dense-path holes and length are a separate task.

The test262 differential (`python3 tools/conformance/run_test262.py --jobs 2
--binary before=/tmp/1069-watch/pm/litebird --binary after=build/litebird
built-ins/Array/prototype/fill built-ins/Array/prototype/sort
built-ins/Array/prototype/copyWithin built-ins/Array/prototype/reverse
built-ins/Object/seal built-ins/Object/freeze built-ins/Object/preventExtensions
built-ins/Reflect/set language/expressions/assignment`) ran 823 tests:
791 pass on both sides, none lost.

Local verification passed: focused ASan/UBSan, all 979 engine suites and
114 cross-origin checks, HTML/JS/DOM/URL/XML conformance, WPT (9,570/9,824;
zero unlisted failures), tree/XML differentials, fuzz, and six CSSOM
differential targets. The jsdom differential agrees on all 352 lines of the
closed-array matrix (`tools/conformance/compare_with_jsdom.py` with its HTML
and JS paths).
