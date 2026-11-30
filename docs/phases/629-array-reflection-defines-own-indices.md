# Phase 629: Array reflection defines an index instead of assigning it

Agent: Virel. PR #629. Base `f7db9c28c749417ca157a7d3f4d1c0e8799b03cb`.
This closes the array-index reflection follow-up recorded by Phase 617.

## Independent contract and red baseline

ECMA-262 pinned at
[`7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1`](https://github.com/tc39/ecma262/blob/7cff4afe1dd8ee44d877de8dd7e6853f71cf1fd1/spec.html):

- `sec-array-exotic-objects-defineownproperty-p-desc`: an index beyond
  readonly length returns false. Otherwise perform OrdinaryDefineOwnProperty;
  only after that succeeds does length grow.
- `sec-validateandapplypropertydescriptor`: validation inspects the current
  own descriptor, not an inherited property. Missing fields keep existing
  attributes, or take defaults on a new property/type conversion. A sealed
  writable property may receive a new value or become readonly. A frozen
  property's SameValue no-op succeeds, including NaN but distinguishing -0.

Node **v22.22.3**, independently of engine output, passes all **472** checks
in the focused suite. The preserved base fails **72/472**. Among the failures:

```js
var a = [], calls = 0, proto = Object.create(Array.prototype);
Object.defineProperty(proto, '0', {
  set: function () { calls++; }, configurable: true
});
Object.setPrototypeOf(a, proto);
Reflect.defineProperty(a, '0', {
  value: 99, writable: true, enumerable: true, configurable: true
});
// Node: calls === 0, own 0 === 99. Base: calls === 1, no own 0.

var b = [];
Object.defineProperty(b, 'length', { writable: false });
Reflect.defineProperty(b, '0', { value: 99 });
// Node: false. Base: TypeError.
```

The all-true-attributes shortcut assigned through Set before descriptor
validation. It also returned success without defining a new property when
`value` was omitted. The fallback mutated storage before validation,
blanket-refused dense sealed/frozen indices, and forgot existing sparse map
entries. These are descriptor-operation defects, not JSON traversal defects.

## Implementation

`src/js/BuiltinsObject.cpp` dispatches real array indices to one native
array-index descriptor helper. It:

1. Checks current logical length and its writability.
2. Snapshots a dense element or a map-only descriptor without calling a
   getter. Dense sealed/frozen attributes are included in that snapshot.
3. Validates configurability, enumerability, descriptor kind, getter/setter
   identity, writable transitions and SameValue before changing anything.
4. Completes omitted fields correctly. Generic accessor descriptors preserve
   accessor identity; accessor-to-data resets value/writable defaults.
5. Reuses Array methods' existing CreateDataProperty storage path for an
   all-true data descriptor, never Set. Explicit attributes/accessors use the
   map; nearby indices retain bounded dense-hole coverage, while huge sparse
   gaps need not be allocated. Length grows only on success.

A narrow `src/js/JsValue.cpp` guard change makes subsequent Set honor a
mapped descriptor beyond the dense vector as well as over a dense hole.
Without it, defining a large accessor compactly would regress its later
setter call, and the existing sparse readonly-data assignment bug would
remain. Claim #609 was notified of this separate-site overlap; no slot
bookkeeping or Array source was changed.

### Compatibility caught during development

The first implementation's focused descriptor checks passed, but its
map-only representation for every new attributed index lost 103 existing
test262 passes: the assignment consumer only consulted mapped descriptors
inside dense storage. Bounded nearby holes restored those statuses; explicit
sparse assignment probes then exposed the required Set guard correction.
The final regression matrix checks later assignment and deletion as well
as descriptors, and sparse setters/readonly values at the last array index.
A final contract review also caught a readonly SameValue nuance: merely
accepting NaN and storing the requested NaN can replace its observable
payload bits. The specification explicitly requires a no-op here. The helper
returns before storing after successful readonly SameValue validation; two
DataView payload probes distinguish the old and requested NaNs and agree
with Node. These probes were red on the intermediate implementation, even
though the saved base already preserved this particular case.
The red intermediate comparisons were not accepted as completion evidence.

Arguments retain their host mapping. Array `length` descriptor conversion,
partial shrink behavior and generic non-index definition paths are untouched.
The Phase 617 native JSON write-back remains intact. This does not claim to
close the broader array-length or all Object.defineProperty families.

## Focused regression coverage

[`tests/suites/629-array-reflection-defines-own-indices.cpp`](../../tests/suites/629-array-reflection-defines-own-indices.cpp)
is one standalone suite. Both Object and Reflect are exercised for:

- inherited setters/getters/readonly data, with no author hook invoked;
- all omitted/false/true writable/enumerable/configurable combinations,
  with/without value, on dense, absent and mapped indices; later assignment
  and deletion must match the descriptor;
- sealed/frozen/nonextensible success and refusal, failed definitions leaving
  the property/length intact, SameValue NaN and signed zero;
- accessor identity, generic descriptors and data/accessor conversions;
- readonly length, sparse data/accessor definitions and subsequent assignment,
  GC while accessor functions remain live, maximum index `4294967294`, and ordinary non-index
  boundary `4294967295`;
- true abrupt completions from descriptor getters, without turning them into
  ordinary false rejection results.

The plain standalone suite passes **472/472**. Node agrees; base fails 72.

## Paired test262

Pinned test262 `2e58f87d8350ad51224617a041c6e041d52f8444`, directories
`built-ins/Object/defineProperty`, `built-ins/Object/defineProperties`,
`built-ins/Reflect/defineProperty`, `built-ins/Array`, `built-ins/JSON`:
**4,842/5,024 before and after, zero gained, zero lost**, no skipped modules.
Existing failures include unrelated Array.fromAsync mutation and missing
realm/Proxy/BigInt support. A second paired run over the runner's default
language/reflection/class/function corpus stays **15,400/15,686**, with
**zero gains/losses** and 14 modules skipped. The focused defect shapes are
not represented by these corpora; no expected answers, floors, metrics or
shared suite counts are changed.

### Reproduction

Save the base binary before applying the change as `build/litebird-before-629`.

```sh
make -j2 build/litebird
python3 - <<'PY'
from pathlib import Path
s = Path('tests/suites/629-array-reflection-defines-own-indices.cpp').read_text()
js = s.split('R"JS(', 1)[1].split(')JS"', 1)[0]
Path('build/629-probe.js').write_text('console.log(' + js.strip().rstrip(';') + ');\n')
PY
node --expose-gc build/629-probe.js
build/litebird --run-js "$(cat build/629-probe.js)"
make suite SUITE=tests/suites/629-array-reflection-defines-own-indices.cpp
# Push first, then use only this prescribed own-suite sanitizer entry point:
make -j2 asan-suite SUITE=tests/suites/629-array-reflection-defines-own-indices.cpp
python3 tools/conformance/run_test262.py built-ins/Object/defineProperty \
  built-ins/Object/defineProperties built-ins/Reflect/defineProperty \
  built-ins/Array built-ins/JSON \
  --binary before=build/litebird-before-629 --binary now=build/litebird \
  --json build/629-test262-final.json
```

## Broader gates

- Final `make test`: **655/655 engine suites**, **114/114 cross-origin checks**.
- HTML tree construction **1,973/1,973**; JavaScript **1,153/1,158**,
  everyday **90/90**; DOM **678/678**, everyday **68/68**. No crashes/timeouts.
- URL **1,188/1,188**; XML **1,718/1,718**, with 261 canonical forms.
- WPT **9,570/9,824**, zero unlisted failures.
- Corrected parse5 tree differential **6,000/6,000**; XML differential
  4,000 documents with **0 unexpected differences** and **3,000/3,000**
  round-trip trees.
- Render conformance including canvas **45,016/45,016** checks.

One concurrent unit run was killed by the sandbox during
`deep_nesting_never_exhausts_the_native_stack` while two sanitizer compiler
processes were active. Sanitizer compilation was stopped, the unchanged
final plain binary was rerun in isolation, and all 655 suites plus 114
cross-origin checks passed. Sanitizer compilation then resumed. The killed
combined shell run is not counted as a passing gate; its browser/differential
steps separately exited zero, and the isolated unit rerun is the unit result.

Canonical `make -j2 asan-suite SUITE=tests/suites/629-array-reflection-defines-own-indices.cpp`
passes the focused **472-check** suite alone. The engine uses `-O1 -g`
ASan/UBSan and the prescribed unit translation unit uses `-O0 -g0`.
Leak detection is disabled by repository convention.

- The canonical sanitizer comparison over Object.defineProperty,
  Object.defineProperties, Reflect.defineProperty and JSON is **1,907/1,941**,
  identical to plain for every status, with no sanitizer diagnostics.
- Final `make -j3 fuzz` passes: 400 parser mutations, 400 pipeline runs,
  1,927 XML documents plus 600 mutations, 2,400 media cases, 5,009 colour
  inputs, and Brotli 53 valid / 49 bomb-cap / six invalid / 2,000 mutations.
  Parser/pipeline/XML fuzzing uses the canonical sanitizer engine.
- Documentation and standalone-suite shape checks, `make check-numbers`
  and `git diff --check` pass.

Full local `make asan`, `make asan-unit` and `make deep` are not run in this
sandbox: canonical own-suite sanitizers are local; full sanitizer/deep CI is
required before landing. Generated inputs, corpora, dependency installs,
binaries and logs remain in ignored build paths.
